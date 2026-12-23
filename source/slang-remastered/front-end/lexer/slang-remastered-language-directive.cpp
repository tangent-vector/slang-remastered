// slang-remastered-language-directive.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-language-directive.h"

//
// # The Language-Directive Scan
//
// This file implements `findLanguageDirectiveLine`, which finds the language-directive
// line of a source unit: the line on which the language directive of the source unit begins.
//
// The section "Language Directive" of the chapter on lexical structure of the
// specification, `spec/specification/lexical.md`, defines the language-directive line by
// two steps, which consider the lines of the source unit in order:
//
// 1. Each blank line and each comment line is skipped.
// 2. The first line that step 1 does not skip is the language-directive line if it
//    begins with the characters `#language`, and a space, a horizontal tab, or the end
//    of the line directly follows them. Otherwise the source unit has no
//    language-directive line.
//
// The comments of this file call those steps step 1 and step 2.
//
// `findLanguageDirectiveLine` first leaves out a byte-order mark at the start of the
// text, which the specification does not count among the characters of a source unit.
// It then carries out step 1 with `findFirstLineNotSkipped` and the test of step 2 with
// `doesLineBeginLanguageDirective`. The file has a section for the tests of single
// characters, one for the division of a text into lines, and one for the two steps.
//
// The scan takes a text to be in the UTF-8 encoding, in which an ASCII character is one
// byte, and no byte of a longer character has the value of an ASCII character. The
// characters of a line break and every character that the two steps name are ASCII
// characters, so the functions of this file test one byte at a time. Only the test for
// the byte-order mark compares the bytes of a longer character.
//
// `source/core` has utilities that decide which characters are whitespace and where a
// line ends: the whitespace predicates of `CharUtil`, `UnownedStringSlice::trimStart`, and
// `StringUtil::extractLine`. The scan would give the same answers with them today,
// although `extractLine` takes a line feed with a carriage return after it for one line
// break, where the specification has two. The scan makes both decisions in functions of
// its own, so that they change only with the specification, and not with a utility that
// the fork's inherited code uses as well. The members of `UnownedStringSlice` that the
// scan calls, such as `startsWith` and `tail`, make no such decision.
//
// This file and its header use no other file of the front end but an imported-names
// header, because `lexer.md` requires that of the scan.
//

namespace SlangRemastered
{

//
// ## Characters
//

/// Is `byte` a space or a horizontal tab?
///
static bool isSpaceOrHorizontalTab(char byte)
{
    return byte == ' ' || byte == '\t';
}

/// Is `byte` a line feed or a carriage return?
///
/// Every line break begins with one of those two characters.
///
static bool isLineFeedOrCarriageReturn(char byte)
{
    return byte == '\n' || byte == '\r';
}

//
// ## Lines
//
// The specification divides a source unit into lines at its line breaks. A line break is
// a line feed, a carriage return, or a carriage return with a line feed directly after
// it.
//
// The specification counts only the lines that hold a character. The functions of this
// file also count an empty line. They find one before a line break that begins the text,
// between two line breaks, and after a line break that ends the text, and they take an
// empty text to hold one empty line. Counting those lines changes no answer of the scan,
// because step 1 skips a line that holds no character.
//

/// Get the length of the first line of `text`, without the line break that ends the line.
///
/// The first line is the part of `text` before its first line break. It is the whole of
/// `text` when `text` holds no line break, and it is empty when `text` begins with a line
/// break.
///
static Index getFirstLineLength(UnownedStringSlice text)
{
    // A line break begins with a line feed or with a carriage return, and the first such
    // character of `text` begins the first line break of `text`, so the first line ends
    // before that character. `length` counts the bytes at the start of `text` that are
    // known to be in the line, so it is also the index of the next byte to test.
    //
    const Index textLength = text.getLength();
    for (Index length = 0; length < textLength; ++length)
    {
        if (isLineFeedOrCarriageReturn(text[length]))
            return length;
    }
    return textLength;
}

/// Get the length of the line break that `text` begins with.
///
/// `text` has to begin with a line feed or with a carriage return.
///
static Index getLineBreakLengthAtStart(UnownedStringSlice text)
{
    SLANG_RELEASE_ASSERT(text.getLength() > 0);
    SLANG_RELEASE_ASSERT(isLineFeedOrCarriageReturn(text[0]));

    // A carriage return with a line feed directly after it is one line break of two
    // characters. Every other line break is one character.
    //
    if (text.startsWith(UnownedStringSlice::fromLiteral("\r\n")))
        return 2;
    return 1;
}

//
// ## The Two Steps
//

/// Get the part of `line` that follows the spaces and the horizontal tabs at its start.
///
/// That part is empty when `line` holds no other character.
///
static UnownedStringSlice getLineWithoutLeadingSpacesAndHorizontalTabs(UnownedStringSlice line)
{
    // The part begins at the first character of `line` that is neither a space nor a
    // horizontal tab, and it is empty when `line` holds no such character.
    //
    const Index lineLength = line.getLength();
    for (Index index = 0; index < lineLength; ++index)
    {
        if (!isSpaceOrHorizontalTab(line[index]))
            return line.tail(index);
    }
    return line.tail(lineLength);
}

/// Is `line` a line that step 1 skips?
///
/// `line` is a line of a source unit, without the line break that ends it. Step 1 skips
/// a blank line and a comment line.
///
static bool isSkippedLine(UnownedStringSlice line)
{
    // Both tests of step 1 disregard the spaces and the horizontal tabs at the start of
    // the line, so we apply them to the part of the line that follows those characters.
    //
    const UnownedStringSlice lineWithoutLeadingSpacesAndHorizontalTabs =
        getLineWithoutLeadingSpacesAndHorizontalTabs(line);

    // A blank line holds no character other than spaces and horizontal tabs, so nothing
    // follows the ones at its start.
    //
    if (lineWithoutLeadingSpacesAndHorizontalTabs.getLength() == 0)
        return true;

    // A comment line is a line in which two forward slashes directly follow the spaces
    // and the horizontal tabs at its start. What comes after the two slashes does not
    // matter, so a line that holds a documentation comment, which begins with three
    // slashes, is a comment line as well.
    //
    if (lineWithoutLeadingSpacesAndHorizontalTabs.startsWith(UnownedStringSlice::fromLiteral("//")))
        return true;

    return false;
}

/// Find the first line of `text` that step 1 does not skip.
///
/// `text` has to begin at the start of a line of a source unit, as a whole source unit
/// and a code block of a source unit do.
///
/// Returns `true` when step 1 does not skip every line of `text`, and then stores in
/// `outLine` the first line that it does not skip, as a part of `text` without the line
/// break that ends the line. Returns `false` when step 1 skips every line of `text`, and
/// then leaves `outLine` as it was.
///
static bool findFirstLineNotSkipped(UnownedStringSlice text, UnownedStringSlice& outLine)
{
    // We examine one line in each pass of the loop, and `remainingText` is the part of
    // `text` that begins with that line. Every text has a first line, which is empty when
    // the text is empty.
    //
    UnownedStringSlice remainingText = text;
    for (;;)
    {
        const UnownedStringSlice line = remainingText.head(getFirstLineLength(remainingText));
        if (!isSkippedLine(line))
        {
            outLine = line;
            return true;
        }

        // When the line that step 1 skips runs to the end of `text`, no line follows it,
        // so step 1 has skipped every line.
        //
        const UnownedStringSlice textAfterLine = remainingText.tail(line.getLength());
        if (textAfterLine.getLength() == 0)
            return false;

        // Otherwise `getFirstLineLength` ended the line before a line feed or a carriage
        // return, so a line break follows the line, and the next line begins after that
        // line break. Each pass that reaches this point shortens `remainingText`, so the
        // loop ends.
        //
        remainingText = textAfterLine.tail(getLineBreakLengthAtStart(textAfterLine));
    }
}

/// Does `line` begin as step 2 requires of the language-directive line?
///
/// `line` is a line of a source unit, without the line break that ends it. Step 2
/// requires the line to begin with the characters `#language`, and requires a space, a
/// horizontal tab, or the end of the line directly after those characters.
///
static bool doesLineBeginLanguageDirective(UnownedStringSlice line)
{
    // Step 2 tests the first characters of the line, and does not disregard spaces and
    // horizontal tabs there as step 1 does, because the specification has the language
    // directive begin with the first character of its line.
    //
    const UnownedStringSlice directiveStart = UnownedStringSlice::fromLiteral("#language");
    if (!line.startsWith(directiveStart))
        return false;

    // The requirement about what follows `#language` keeps a line that begins with a
    // longer word, such as `#languages`, from being the language-directive line. The
    // section of the specification marks that requirement as an open issue.
    //
    const UnownedStringSlice lineAfterDirectiveStart = line.tail(directiveStart.getLength());
    if (lineAfterDirectiveStart.getLength() == 0)
        return true;
    return isSpaceOrHorizontalTab(lineAfterDirectiveStart[0]);
}

bool findLanguageDirectiveLine(
    UnownedStringSlice text,
    UnownedStringSlice& outLanguageDirectiveLine)
{
    // The specification says that a byte-order mark at the start of the UTF-8 encoding of
    // a source unit is not a character of the source unit, and a caller can pass that
    // encoding as it is. The first line therefore begins after the three bytes that
    // encode the mark, when `text` begins with them.
    //
    const UnownedStringSlice byteOrderMark = UnownedStringSlice::fromLiteral("\xEF\xBB\xBF");
    UnownedStringSlice textAfterByteOrderMark = text;
    if (text.startsWith(byteOrderMark))
        textAfterByteOrderMark = text.tail(byteOrderMark.getLength());

    // Step 1 skips the blank lines and the comment lines at the start of the source unit.
    // When it skips every line, the source unit has no language-directive line. We put
    // the line that it finds into `firstLineNotSkipped`, because step 2 can still reject
    // that line, and the function then has to leave `outLanguageDirectiveLine` as it was.
    //
    UnownedStringSlice firstLineNotSkipped;
    if (!findFirstLineNotSkipped(textAfterByteOrderMark, firstLineNotSkipped))
        return false;

    // Step 2 applies to the first line that step 1 does not skip, and to no line after
    // it, so that line alone decides the answer.
    //
    if (!doesLineBeginLanguageDirective(firstLineNotSkipped))
        return false;
    outLanguageDirectiveLine = firstLineNotSkipped;
    return true;
}

} // namespace SlangRemastered
