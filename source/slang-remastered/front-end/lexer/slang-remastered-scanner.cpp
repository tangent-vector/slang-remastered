// slang-remastered-scanner.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-scanner.h"

//
// # The Scanner
//
// This file implements the scanner, which scans the lexeme at the start of a text.
//
// The chapter on lexical structure of the specification, `spec/specification/lexical.md`,
// defines the lexemes: its lexical grammar gives their forms, and its prose says where a
// lexeme ends. The scanner follows that grammar production by production. We divide the
// work among functions by the productions of the grammar:
//
// - A function whose name begins with `scan` implements the productions that the first
//   comment in its body quotes. It scans a lexeme that those productions match, from a
//   text that is known to begin with such a lexeme.
// - `tryScanLexeme` finds, from the first byte of a text, the function that scans the
//   lexeme that the text begins with, and calls that function.
//
// More than one prefix of a text can match the productions that a function implements.
// The specification then says which prefix is the lexeme, and the function scans that
// prefix.
//
// The scanner takes a text to be in the UTF-8 encoding, in which an ASCII character is
// one byte, and no byte of a longer character has the value of an ASCII character. Every
// lexeme that the scanner scans so far consists of ASCII characters, so the functions of
// this file test one byte at a time.
//

namespace SlangRemastered
{

/// Get the length of the run of bytes at the start of `text` that satisfy `isInRun`.
///
/// The run ends before the first byte that does not satisfy `isInRun`, or at the end of
/// `text`. The run consists of whole characters when `isInRun` gives the same answer for
/// every byte of a character that is longer than one byte, as it does when it accepts
/// ASCII characters only.
///
static Index getRunLength(UnownedStringSlice text, bool (*isInRun)(char))
{
    // `length` counts the bytes at the start of `text` that are known to be in the run,
    // so it is also the index of the next byte to test.
    //
    const Index textLength = text.getLength();
    for (Index length = 0; length < textLength; ++length)
    {
        if (!isInRun(text[length]))
            return length;
    }
    return textLength;
}

//
// ## Whitespace
//
// The two predicates of this section accept the characters that the productions of the
// specification name. `CharUtil`, in `source/core/slang-char-util.h`, has the predicates
// `isHorizontalWhitespace` and `isVerticalWhitespace`, which accept the same characters.
// The scanner has its own, so that what it accepts changes only with the specification
// of the new language, and not with a utility that the fork inherited from the Slang
// project and that other code uses as well.
//

/// Is `byte` a space or a horizontal tab, the two characters of horizontal whitespace?
///
static bool isHorizontalSpaceByte(char byte)
{
    return byte == ' ' || byte == '\t';
}

/// Scan the horizontal whitespace at the start of `text`.
///
/// `text` must begin with a space or with a horizontal tab.
///
static ScannedLexeme scanHorizontalSpace(UnownedStringSlice text)
{
    // The production is:
    //
    //     HorizontalSpace : (' ' | '\t')+ ;
    //
    // The specification says that the lexeme extends to the first character that is
    // neither a space nor a horizontal tab, or to the end of the source unit. The end of
    // `text` is the end of the source unit for the scanner, so the lexeme is the whole
    // run of spaces and horizontal tabs at the start of `text`.
    //
    const Index length = getRunLength(text, isHorizontalSpaceByte);

    // The function requires `text` to begin with a space or with a horizontal tab, so
    // the run is not empty.
    //
    SLANG_RELEASE_ASSERT(length > 0);
    return ScannedLexeme{LexemeKind::HorizontalSpace, text.head(length)};
}

/// Is `byte` a line feed or a carriage return, the two characters that a line break can
/// begin with?
///
static bool isLineBreakStartByte(char byte)
{
    return byte == '\n' || byte == '\r';
}

/// Scan the line break at the start of `text`.
///
/// `text` must begin with a line feed or with a carriage return.
///
static ScannedLexeme scanLineBreak(UnownedStringSlice text)
{
    // The productions are:
    //
    //     LineBreak
    //       => '\n'
    //       => '\r'
    //       => '\r' '\n'
    //
    // Each of them begins with a line feed or with a carriage return, which is what the
    // function requires of `text`, and what the two assertions check.
    //
    SLANG_RELEASE_ASSERT(text.getLength() > 0);
    SLANG_RELEASE_ASSERT(isLineBreakStartByte(text[0]));

    // The specification says that a carriage return with a line feed directly after it
    // is one line break, and not two. In every other case the line break is the first
    // character alone. In particular, a line feed with a carriage return after it is two
    // line breaks.
    //
    Index length = 1;
    if (text.startsWith(UnownedStringSlice::fromLiteral("\r\n")))
        length = 2;
    return ScannedLexeme{LexemeKind::LineBreak, text.head(length)};
}

//
// ## Finding the Function That Scans a Lexeme
//

bool tryScanLexeme(UnownedStringSlice text, ScannedLexeme& outLexeme)
{
    // An empty text begins with no lexeme.
    //
    if (text.getLength() == 0)
        return false;

    // We find the function from the first byte of `text`, with one test for each function
    // whose name begins with `scan`, in the order in which the lexical grammar gives the
    // productions that those functions implement. The order does not affect the result,
    // because no byte passes more than one of the tests.
    //
    const char firstByte = text[0];
    if (isHorizontalSpaceByte(firstByte))
    {
        outLexeme = scanHorizontalSpace(text);
        return true;
    }
    if (isLineBreakStartByte(firstByte))
    {
        outLexeme = scanLineBreak(text);
        return true;
    }

    // When execution reaches this point, `text` begins with no lexeme of a kind that the
    // schema defines.
    //
    return false;
}

} // namespace SlangRemastered
