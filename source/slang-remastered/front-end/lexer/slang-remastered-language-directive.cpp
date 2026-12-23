// slang-remastered-language-directive.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-language-directive.h"

//
// # The Language-Directive Scan
//
// This file implements `findLanguageDirectiveLine`, which finds the directive line of a
// source unit: the line that holds the language directive of the source unit.
//
// The section "Language Directive" of the chapter on lexical structure of the
// specification, `spec/specification/lexical.md`, defines the directive line by two
// steps, which consider the lines of the source unit in order:
//
// 1. Each line that is blank, and each line that is a comment line, is skipped.
// 2. The first line that step 1 does not skip is the directive line if it begins with
//    the characters `#language`, and a space, a horizontal tab, or the end of the line
//    follows them. Otherwise the source unit has no directive line.
//
// `findLanguageDirectiveLine` carries out the two steps on one line at a time, from the
// first line of the text. Each of the other functions of this file answers one question
// that the steps ask about the text:
//
// - `getFirstLineLength` and `getLineBreakLengthAtStart` say where a line ends, and where
//   the line after it begins.
// - `isSkippedLine` says whether step 1 skips a line.
// - `doesLineBeginLanguageDirective` says whether a line begins as step 2 requires of the
//   directive line.
//
// The scan takes a text to be in the UTF-8 encoding, in which an ASCII character is one
// byte, and no byte of a longer character has the value of an ASCII character. Every
// character that the two steps name is an ASCII character, so the functions of this file
// test one byte at a time.
//
// This file uses no other file of the front end, because `lexer.md` requires the scan to
// be separate from the rest of the lexer.
//

namespace SlangRemastered
{

using Slang::Index;
using Slang::UnownedStringSlice;

//
// ## Lines
//
// The specification divides a source unit into lines at its line breaks. A line break is
// a line feed, a carriage return, or a carriage return with a line feed directly after
// it.
//
// `CharUtil`, in `source/core/slang-char-util.h`, has predicates that accept the same
// characters as `doesByteBeginLineBreak` and as `isSpaceOrHorizontalTab`, which is in the
// next section. The scan has its own, so that what it accepts changes only with the
// specification of the new language, and not with a utility that the inherited code
// shares.
//

/// Is `byte` a line feed or a carriage return, the two characters that a line break can
/// begin with?
///
static bool doesByteBeginLineBreak(char byte)
{
    return byte == '\n' || byte == '\r';
}

/// Get the length of the first line of `text`, without the line break that ends the line.
///
/// The first line is the part of `text` before its first line break. It is the whole of
/// `text` when `text` holds no line break, and it is empty when `text` begins with a line
/// break.
///
static Index getFirstLineLength(UnownedStringSlice text)
{
    // Every line break begins with a line feed or with a carriage return, and each of
    // those two characters begins a line break wherever it stands, so the first line ends
    // before the first of them. `length` counts the bytes at the start of `text` that are
    // known to be in the line, so it is also the index of the next byte to test.
    //
    const Index textLength = text.getLength();
    for (Index length = 0; length < textLength; ++length)
    {
        if (doesByteBeginLineBreak(text[length]))
            return length;
    }
    return textLength;
}

/// Get the length of the line break at the start of `text`.
///
/// Returns zero when `text` does not begin with a line break.
///
static Index getLineBreakLengthAtStart(UnownedStringSlice text)
{
    if (text.getLength() == 0)
        return 0;
    if (!doesByteBeginLineBreak(text[0]))
        return 0;

    // The specification says that a carriage return with a line feed directly after it
    // is one line break, and not two. In every other case the line break is the first
    // character alone.
    //
    if (text.startsWith(UnownedStringSlice::fromLiteral("\r\n")))
        return 2;
    return 1;
}

//
// ## The Two Steps
//

/// Is `byte` a space or a horizontal tab?
///
static bool isSpaceOrHorizontalTab(char byte)
{
    return byte == ' ' || byte == '\t';
}

/// Get the part of `line` that follows the spaces and the horizontal tabs at its start.
///
/// That part is empty when `line` holds no other character.
///
static UnownedStringSlice getLineAfterLeadingHorizontalSpace(UnownedStringSlice line)
{
    const Index lineLength = line.getLength();
    for (Index index = 0; index < lineLength; ++index)
    {
        if (!isSpaceOrHorizontalTab(line[index]))
            return line.tail(index);
    }
    return line.tail(lineLength);
}

/// Does step 1 of the scan skip `line`?
///
/// `line` is a line of a source unit, without the line break that ends it. Step 1 skips
/// a line that is blank, and a line that is a comment line.
///
static bool isSkippedLine(UnownedStringSlice line)
{
    // Both tests of step 1 disregard the spaces and the horizontal tabs at the start of
    // the line, so we apply them to the part of the line that follows those characters.
    //
    const UnownedStringSlice lineAfterHorizontalSpace = getLineAfterLeadingHorizontalSpace(line);

    // A blank line holds no character other than spaces and horizontal tabs, so nothing
    // follows the ones at its start.
    //
    if (lineAfterHorizontalSpace.getLength() == 0)
        return true;

    // A comment line is a line in which two forward slashes follow the spaces and the
    // horizontal tabs at its start. What comes after the two slashes does not matter, so
    // a line that holds a documentation comment, which begins with three slashes, is a
    // comment line as well.
    //
    if (lineAfterHorizontalSpace.startsWith(UnownedStringSlice::fromLiteral("//")))
        return true;

    return false;
}

/// Does `line` begin as step 2 of the scan requires of the directive line?
///
/// `line` is a line of a source unit, without the line break that ends it. Step 2
/// requires the line to begin with the characters `#language`, and requires a space, a
/// horizontal tab, or the end of the line directly after those characters.
///
static bool doesLineBeginLanguageDirective(UnownedStringSlice line)
{
    const UnownedStringSlice directiveStart = UnownedStringSlice::fromLiteral("#language");
    if (!line.startsWith(directiveStart))
        return false;

    // The requirement about what follows `#language` keeps a line that begins with a
    // longer word, such as `#languages`, from being the directive line.
    //
    const UnownedStringSlice lineAfterDirectiveStart = line.tail(directiveStart.getLength());
    if (lineAfterDirectiveStart.getLength() == 0)
        return true;
    return isSpaceOrHorizontalTab(lineAfterDirectiveStart[0]);
}

bool findLanguageDirectiveLine(UnownedStringSlice text, UnownedStringSlice& outDirectiveLine)
{
    // The specification says that a byte-order mark at the start of the UTF-8 encoding of
    // a source unit is not a character of the source unit. The first line therefore
    // begins after the three bytes that encode the mark, when `text` begins with them.
    //
    UnownedStringSlice remainingText = text;
    const UnownedStringSlice byteOrderMark = UnownedStringSlice::fromLiteral("\xEF\xBB\xBF");
    if (remainingText.startsWith(byteOrderMark))
        remainingText = remainingText.tail(byteOrderMark.getLength());

    // We examine one line in each pass of the loop. `remainingText` is the part of `text`
    // from the start of the line that the pass examines. When it is empty, `text` has no
    // further line to examine.
    //
    while (remainingText.getLength() > 0)
    {
        const UnownedStringSlice line = remainingText.head(getFirstLineLength(remainingText));

        // Step 2 applies to the first line that step 1 does not skip, and to no line
        // after it, so that line alone decides the answer.
        //
        if (!isSkippedLine(line))
        {
            if (!doesLineBeginLanguageDirective(line))
                return false;
            outDirectiveLine = line;
            return true;
        }

        // Step 1 skips the line, so we go on to the line that begins after the line break
        // that ends it. The pass removes at least one byte from `remainingText`, so the
        // loop ends: `remainingText` is not empty, so when the line is empty, a line break
        // follows it.
        //
        const UnownedStringSlice textAfterLine = remainingText.tail(line.getLength());
        remainingText = textAfterLine.tail(getLineBreakLengthAtStart(textAfterLine));
    }

    // When execution reaches this point, step 1 has skipped every line of `text`, so the
    // source unit has no directive line.
    //
    return false;
}

} // namespace SlangRemastered
