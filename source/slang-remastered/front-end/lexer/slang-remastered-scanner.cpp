// slang-remastered-scanner.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-scanner.h"

//
// # The Scanner
//
// This file implements the scanner, which scans the lexeme at the start of a text.
//
// The chapter on lexical structure of the specification, `spec/specification/lexical.md`,
// defines the lexemes: its lexical grammar gives their forms, and its prose says where a
// lexeme ends, and which kind a lexeme has when the productions of two lexeme kinds both
// match it. The scanner follows that grammar production by production. We divide the
// work among functions by the productions of the grammar:
//
// - A function whose name begins with `scan` implements the productions that the first
//   comment in its body quotes. It scans a lexeme that those productions match, from a
//   text that is known to begin with such a lexeme. A function implements the productions
//   of two kinds of lexeme when one lexeme can match the productions of both, and it then
//   decides the kind of the lexeme as the specification says.
// - `tryScanLexeme` finds, from the first bytes of a text, the function that scans the
//   lexeme that the text begins with, and calls that function.
//
// More than one prefix of a text can match the productions that a function implements.
// The specification then says which prefix is the lexeme, and the function scans that
// prefix.
//
// The scanner takes a text to be in the UTF-8 encoding, in which an ASCII character is
// one byte, and no byte of a longer character has the value of an ASCII character. So
// far, every character for which a function of this file tests is an ASCII character, so
// the functions test one byte at a time.
//
// The scanner does not check that a text is well-formed UTF-8. Where a production matches
// every character but the ones that it names, a function takes every byte but the bytes
// of those characters, so a lexeme can hold bytes that are part of no character.
//

namespace SlangRemastered
{

/// Get the length of the run of bytes at the start of `text` that satisfy `isInRun`.
///
/// The run ends before the first byte that does not satisfy `isInRun`, or at the end of
/// `text`. The run consists of whole characters when `text` is well-formed UTF-8 and
/// `isInRun` gives the same answer for every byte of a character that is longer than one
/// byte. A predicate that accepts only ASCII characters rejects every byte of a longer
/// character, so a run of bytes that satisfy it consists of whole characters in any text.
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
// ## Comments
//

/// Is `byte` a slash?
///
static bool isSlashByte(char byte)
{
    return byte == '/';
}

/// Is `byte` a byte that cannot begin a line break?
///
/// Every byte other than a line feed and a carriage return is such a byte. That includes
/// every byte of a character that is longer than one byte, so a run of such bytes in a
/// text that is well-formed UTF-8 consists of whole characters. It also includes a byte
/// that is part of no character, in a text that is not well formed.
///
static bool isNotLineBreakStartByte(char byte)
{
    return !isLineBreakStartByte(byte);
}

/// Scan the line comment or the documentation line comment at the start of `text`.
///
/// `text` must begin with at least two slashes. The spelling of the result ends before
/// the first line feed or carriage return of `text`, or at the end of `text`. Its kind is
/// `DocLineComment` when `text` begins with exactly three slashes, and `LineComment` otherwise.
///
static ScannedLexeme scanLineOrDocLineComment(UnownedStringSlice text)
{
    // The productions are:
    //
    //     LineComment
    //         => `//` (UnicodeScalar - LineBreak)*
    //
    //     DocLineComment
    //         => `///` (UnicodeScalar - LineBreak)*
    //
    // A lexeme that either production matches begins with at least two slashes, which
    // is what the function requires of `text`, and what the assertion checks.
    //
    const Index leadingSlashCount = getRunLength(text, isSlashByte);
    SLANG_RELEASE_ASSERT(leadingSlashCount >= 2);

    // The specification says that a line comment or a documentation line comment extends
    // to the next line break, or to the end of the source unit. A line break begins with
    // a line feed or with a carriage return, so the comment is the run of bytes that are
    // neither. A slash is neither, so the run holds the slashes that the comment begins
    // with. A backslash is neither as well, and the scanner eliminates no escaped line
    // break, so a backslash before the line break is the last byte of the comment. The
    // scanner does not check that `text` is well-formed UTF-8, so the run can hold bytes
    // that are part of no character, which `UnicodeScalar` does not match.
    //
    const Index length = getRunLength(text, isNotLineBreakStartByte);

    // A text that begins with three or more slashes matches both productions. The
    // specification says that a comment that begins with exactly three slashes is a
    // documentation line comment, and that a comment that begins with exactly two
    // slashes, or with four or more, is a line comment.
    //
    LexemeKind kind = LexemeKind::LineComment;
    if (leadingSlashCount == 3)
        kind = LexemeKind::DocLineComment;
    return ScannedLexeme{kind, text.head(length)};
}

//
// ## Identifiers
//

/// Is `byte` a letter of the ASCII characters, in upper case or in lower case?
///
static bool isLetterByte(char byte)
{
    if (byte >= 'A' && byte <= 'Z')
        return true;
    return byte >= 'a' && byte <= 'z';
}

/// Is `byte` one of the ten digits `0` to `9`?
///
static bool isDigitByte(char byte)
{
    return byte >= '0' && byte <= '9';
}

/// Is `byte` a character that an identifier can begin with?
///
static bool isIdentifierStartByte(char byte)
{
    // The production is:
    //
    //     IdentifierStart
    //         => [A-Za-z_]
    //
    if (isLetterByte(byte))
        return true;
    return byte == '_';
}

/// Is `byte` a character that an identifier can continue with?
///
static bool isIdentifierContinueByte(char byte)
{
    // The productions are:
    //
    //     IdentifierContinue
    //         => IdentifierStart
    //         => [0-9]
    //
    if (isIdentifierStartByte(byte))
        return true;
    return isDigitByte(byte);
}

/// Scan the identifier or the underscore at the start of `text`.
///
/// `text` must begin with a character that an identifier can begin with. The spelling of
/// the result is the run of characters at the start of `text` that an identifier can
/// continue with. The kind of the result is `Underscore` when that run is a single
/// underscore, and `Identifier` otherwise.
///
static ScannedLexeme scanIdentifierOrUnderscore(UnownedStringSlice text)
{
    // The productions are:
    //
    //     Identifier
    //         => (IdentifierStart IdentifierContinue*) - `_`
    //
    //     Punctuation
    //         => `_`
    //
    // Between them, the two productions match every sequence of one `IdentifierStart`
    // and any number of `IdentifierContinue`, and nothing else that begins with an
    // `IdentifierStart`. The assertion checks what the function requires of `text`.
    //
    SLANG_RELEASE_ASSERT(text.getLength() > 0);
    SLANG_RELEASE_ASSERT(isIdentifierStartByte(text[0]));

    // The specification says that an identifier extends up to the next character that
    // cannot continue one, or to the end of the source unit, and that a single underscore
    // is a lexeme only where such a character or the end of the source unit follows it.
    // The lexeme is therefore the whole run of bytes that can continue an identifier. The
    // run holds the first byte of `text`, because every `IdentifierStart` is an
    // `IdentifierContinue`.
    //
    const Index length = getRunLength(text, isIdentifierContinueByte);

    // The two productions divide those sequences between them: a lexeme that is a single
    // underscore is an underscore, and every other lexeme is an identifier.
    //
    LexemeKind kind = LexemeKind::Identifier;
    if (length == 1 && text[0] == '_')
        kind = LexemeKind::Underscore;
    return ScannedLexeme{kind, text.head(length)};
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

    // We find the function from the first bytes of `text`, with one test for each function
    // whose name begins with `scan`. The tests are in the order in which the lexical
    // grammar gives the first production that each function implements, so that a
    // maintainer finds the place of a test from the place of its production. The order
    // does not affect the result, because no text passes more than one of the tests.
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
    if (text.startsWith(UnownedStringSlice::fromLiteral("//")))
    {
        outLexeme = scanLineOrDocLineComment(text);
        return true;
    }
    if (isIdentifierStartByte(firstByte))
    {
        outLexeme = scanIdentifierOrUnderscore(text);
        return true;
    }

    // When execution reaches this point, `text` begins with no lexeme of a kind that the
    // schema defines.
    //
    return false;
}

} // namespace SlangRemastered
