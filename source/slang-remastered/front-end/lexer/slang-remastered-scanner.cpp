// slang-remastered-scanner.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-scanner.h"

#include "slang-remastered/front-end/lexer/slang-remastered-utf8.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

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
// - `scanLexeme` finds, from the first bytes of a text, the function that scans the
//   lexeme that the text begins with, and calls that function.
//
// The scanner takes a text to be in the UTF-8 encoding, in which an ASCII character is
// one byte, and no byte of a longer character has the value of an ASCII character. Every
// character that the lexical grammar names is an ASCII character, so the functions test
// one byte at a time, and they decode a character only where they have to know how many
// bytes a character outside ASCII has.
//
// A grammar accepts or rejects a text, and the scanner must instead go on after an
// error. Where a text begins like a lexeme and then departs from every production, the
// function that scans the lexeme reports an error, and scans a *malformed* lexeme that
// covers the text that a programmer most plausibly meant as one lexeme. The comment at
// each such place says what the malformed lexeme covers.
//

namespace SlangRemastered
{

//
// ## Reporting Diagnostics
//

bool shouldReportLexicalDiagnosticTo(DiagnosticSink* sink)
{
    static const int kMaxErrorCount = 100;
    return sink->getErrorCount() <= kMaxErrorCount;
}

namespace
{

/// The place to which the scanning functions report diagnostics about a text.
///
struct ScanDiagnostics
{
    /// The source location of the first byte of the text.
    ///
    SourceLoc textLoc;

    /// The sink that takes the diagnostics.
    ///
    DiagnosticSink* sink;

    /// Get the source range of the bytes of the text from the offset `beginOffset` up to,
    /// but not including, the offset `endOffset`.
    ///
    SourceRange getRange(Index beginOffset, Index endOffset) const
    {
        return SourceRange(textLoc + beginOffset, textLoc + endOffset);
    }

    /// Report a diagnostic of the catalog `slang-lexer-diagnostic-defs.h`, at the byte of
    /// the text at `offset`, unless the sink takes no more lexical diagnostics.
    ///
    template<typename... Args>
    void report(Index offset, const DiagnosticInfo& info, const Args&... args) const
    {
        if (!shouldReportLexicalDiagnosticTo(sink))
            return;
        sink->diagnose(textLoc + offset, info, args...);
    }

    /// Report a diagnostic through its diagnostic struct, unless the sink takes no more
    /// lexical diagnostics.
    ///
    template<typename DiagnosticStruct>
    void report(const DiagnosticStruct& diagnostic) const
    {
        if (!shouldReportLexicalDiagnosticTo(sink))
            return;
        sink->diagnose(diagnostic);
    }
};

} // namespace

//
// ## Examining a Text
//

/// Get the length of the run of bytes at the start of `text` that satisfy `isInRun`.
///
/// The run ends before the first byte that does not satisfy `isInRun`, or at the end of
/// `text`. A predicate that accepts only ASCII characters rejects every byte of a longer
/// character, so a run of bytes that satisfy it consists of whole characters.
///
static Index getRunLength(UnownedStringSlice text, bool (*isInRun)(char))
{
    const Index textLength = text.getLength();
    for (Index length = 0; length < textLength; ++length)
    {
        if (!isInRun(text[length]))
            return length;
    }
    return textLength;
}

/// Get the byte of `text` at `offset`, or a NUL byte when `text` has no byte there.
///
/// A caller compares the result with characters that a lexeme can continue with, or
/// passes it to a predicate that accepts such characters. No lexeme continues with a NUL
/// character, so a caller treats the end of `text` like a character that ends the lexeme,
/// and needs no separate test for the end.
///
static char getByteOrNUL(UnownedStringSlice text, Index offset)
{
    if (offset >= text.getLength())
        return '\0';
    return text[offset];
}

/// Get the part of `text` that begins at `offset` and ends where `text` ends.
///
static UnownedStringSlice getRest(UnownedStringSlice text, Index offset)
{
    return UnownedStringSlice(text.begin() + offset, text.end());
}

//
// ## Whitespace
//
// The predicates of this section accept the characters that the productions of the
// specification name. `CharUtil`, in `source/core/slang-char-util.h`, has predicates
// that accept the same characters. The scanner has its own, so that what it accepts
// changes only with the specification of the new language, and not with a utility that
// the fork inherited from the Slang project and that other code uses as well.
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
    //     HorizontalSpace => (` ` | `\t`)+
    //
    // The lexeme is the whole run of spaces and horizontal tabs at the start of `text`.
    //
    const Index length = getRunLength(text, isHorizontalSpaceByte);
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
    //         => `\n`
    //         => `\r`
    //         => `\r` `\n`
    //
    SLANG_RELEASE_ASSERT(isLineBreakStartByte(getByteOrNUL(text, 0)));

    // A carriage return with a line feed directly after it is one line break, and not
    // two. In every other case the line break is the first character alone. In
    // particular, a line feed with a carriage return after it is two line breaks.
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
static bool isNotLineBreakStartByte(char byte)
{
    return !isLineBreakStartByte(byte);
}

/// Scan the line comment or the documentation line comment at the start of `text`.
///
/// `text` must begin with two slashes.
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
    const Index leadingSlashCount = getRunLength(text, isSlashByte);
    SLANG_RELEASE_ASSERT(leadingSlashCount >= 2);

    // A comment of either kind extends to the next line break, or to the end of the
    // text. A line break begins with a line feed or with a carriage return, so the
    // comment is the run of bytes that are neither. A backslash is neither as well, and
    // the language has no escaped line breaks, so a backslash before the line break is
    // the last byte of the comment.
    //
    const Index length = getRunLength(text, isNotLineBreakStartByte);

    // A text that begins with three or more slashes matches both productions. A comment
    // that begins with exactly three slashes is a documentation line comment. A comment
    // that begins with four or more is a line comment, so that a row of slashes that
    // divides the parts of a file documents nothing.
    //
    LexemeKind kind = LexemeKind::LineComment;
    if (leadingSlashCount == 3)
        kind = LexemeKind::DocLineComment;
    return ScannedLexeme{kind, text.head(length)};
}

/// Does `text`, which begins a block comment, begin a documentation block comment?
///
static bool doesBeginDocBlockComment(UnownedStringSlice text)
{
    // A documentation block comment begins with `/**`. Two comments that begin so are
    // ordinary block comments nevertheless: the empty comment `/**/`, whose second
    // asterisk belongs to its end, and a comment that begins with `/***`, which is a row
    // of asterisks that divides the parts of a file. A fourth character that is neither
    // a slash nor an asterisk excludes both.
    //
    if (!text.startsWith(UnownedStringSlice::fromLiteral("/**")))
        return false;
    if (text.getLength() < 4)
        return false;
    const char fourthByte = text[3];
    if (fourthByte == '/')
        return false;
    return fourthByte != '*';
}

/// Scan the block comment or the documentation block comment at the start of `text`.
///
/// `text` must begin with `/*`.
///
static ScannedLexeme scanBlockOrDocBlockComment(
    UnownedStringSlice text,
    const ScanDiagnostics& diagnostics)
{
    // The productions are:
    //
    //     BlockComment
    //         => `/*` BlockCommentContent `*/`
    //
    //     DocBlockComment
    //         => `/**` BlockCommentContent `*/`
    //
    // `BlockCommentContent` is any sequence of characters that does not contain `*/`, so
    // the comment ends with the first `*/` after the `/*` that begins it. The search
    // starts after that `/*`, because the asterisk of `/*/` does not end the comment.
    //
    SLANG_RELEASE_ASSERT(text.startsWith(UnownedStringSlice::fromLiteral("/*")));
    LexemeKind kind = LexemeKind::BlockComment;
    if (doesBeginDocBlockComment(text))
        kind = LexemeKind::DocBlockComment;

    const Index textLength = text.getLength();
    for (Index offset = 2; offset + 1 < textLength; ++offset)
    {
        const char byte = text[offset];
        const char nextByte = text[offset + 1];
        if (byte == '*' && nextByte == '/')
            return ScannedLexeme{kind, text.head(offset + 2)};

        // Block comments do not nest, so a `/*` inside a comment begins nothing. It
        // suggests that the programmer expected nesting, so we warn about it. We go on
        // with the asterisk of the `/*`, and not with the byte after it, because that
        // asterisk can begin the `*/` that ends the comment.
        //
        if (byte == '/' && nextByte == '*')
        {
            diagnostics.report(Diagnostics::BlockCommentStartInBlockComment{
                .location = diagnostics.getRange(offset, offset + 2)});
        }
    }

    // When execution reaches this point, the text holds no `*/` that ends the comment.
    // The malformed lexeme covers the rest of the text, because nothing says where the
    // programmer meant the comment to end.
    //
    diagnostics.report(
        Diagnostics::UnterminatedBlockComment{.location = diagnostics.getRange(0, 2)});
    return ScannedLexeme{kind, text, true};
}

//
// ## Identifiers
//

/// Is `byte` a decimal digit?
///
static bool isDecimalDigitByte(char byte)
{
    return byte >= '0' && byte <= '9';
}

/// Is `byte` a character that an identifier can begin with?
///
static bool isIdentifierStartByte(char byte)
{
    // The production is:
    //
    //     IdentifierStart => [A-Za-z_]
    //
    if (byte >= 'A' && byte <= 'Z')
        return true;
    if (byte >= 'a' && byte <= 'z')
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
    return isDecimalDigitByte(byte);
}

/// Scan the identifier or the underscore at the start of `text`.
///
/// `text` must begin with a character that an identifier can begin with.
///
static ScannedLexeme scanIdentifierOrUnderscore(UnownedStringSlice text)
{
    // The productions are:
    //
    //     Identifier => (IdentifierStart IdentifierContinue*) - `_`
    //
    //     Punctuation => `_`
    //
    // Between them, the two productions match every sequence of one `IdentifierStart`
    // and any number of `IdentifierContinue`, and the lexeme is the longest such
    // sequence. Every `IdentifierStart` is an `IdentifierContinue`, so that sequence is
    // the run of characters that an identifier can continue with.
    //
    SLANG_RELEASE_ASSERT(isIdentifierStartByte(getByteOrNUL(text, 0)));
    const Index length = getRunLength(text, isIdentifierContinueByte);
    const UnownedStringSlice spelling = text.head(length);

    // A lexeme that is exactly `_` is the punctuation, and every other one is an
    // identifier.
    //
    LexemeKind kind = LexemeKind::Identifier;
    if (spelling == UnownedStringSlice::fromLiteral("_"))
        kind = LexemeKind::Underscore;
    return ScannedLexeme{kind, spelling};
}

//
// ## Numeric Literals
//
// A numeric literal is in one of three radixes, and the forms of the three differ, so
// each radix has a function. The functions share three parts of a literal: a run of
// digits, an exponent, and a suffix.
//

/// Is `byte` a hexadecimal digit?
///
static bool isHexadecimalDigitByte(char byte)
{
    if (isDecimalDigitByte(byte))
        return true;
    if (byte >= 'A' && byte <= 'F')
        return true;
    return byte >= 'a' && byte <= 'f';
}

/// Get the length of the digits at the start of `text`, for the radix whose digits
/// `isDigit` accepts.
///
/// Returns 0 when `text` does not begin with a digit.
///
static Index getDigitsLength(UnownedStringSlice text, bool (*isDigit)(char))
{
    // The productions have one form for every radix, which is that of the decimal one:
    //
    //     DecimalDigits => [0-9] ([0-9] | `_`)*
    //
    // A digit separator can stand anywhere after the first digit. The digits are the
    // longest match, so they take every separator that follows them, and a suffix after
    // them never begins with an underscore.
    //
    if (!isDigit(getByteOrNUL(text, 0)))
        return 0;

    Index length = 1;
    for (;;)
    {
        const char byte = getByteOrNUL(text, length);
        if (!isDigit(byte) && byte != '_')
            return length;
        ++length;
    }
}

/// Get the length of the suffix of a numeric literal at the start of `text`.
///
/// Returns 0 when `text` begins with no suffix.
///
static Index getNumericLiteralSuffixLength(UnownedStringSlice text)
{
    // The production is:
    //
    //     NumericLiteralSuffix => Identifier
    //
    // A suffix follows the rest of its literal directly. Which suffixes mean something
    // is a rule of semantic checking.
    //
    if (!isIdentifierStartByte(getByteOrNUL(text, 0)))
        return 0;
    return getRunLength(text, isIdentifierContinueByte);
}

namespace
{

/// The exponent of a numeric literal, as `scanExponent` found it.
///
struct ScannedExponent
{
    /// The number of bytes that the exponent covers.
    ///
    Index length;

    /// Does the exponent have the digits that its production requires?
    ///
    bool isWellFormed;
};

} // namespace

/// Scan the exponent of a numeric literal at the start of `text`.
///
/// `text` must begin with the letter that marks an exponent in the radix of the literal:
/// `e` or `E` in a decimal literal, and `p` or `P` in a hexadecimal one.
///
static ScannedExponent scanExponent(UnownedStringSlice text)
{
    // The productions are:
    //
    //     Exponent => [eE] Sign? DecimalDigits
    //
    //     BinaryExponent => [pP] Sign? DecimalDigits
    //
    //     Sign => `+` | `-`
    //
    Index length = 1;
    const char signByte = getByteOrNUL(text, length);
    if (signByte == '+' || signByte == '-')
        ++length;

    const Index digitsLength = getDigitsLength(getRest(text, length), isDecimalDigitByte);
    if (digitsLength > 0)
        return ScannedExponent{length + digitsLength, true};

    // The letter always begins an exponent, so an exponent without digits is an error,
    // and not the start of a suffix. The malformed exponent covers the characters that an
    // identifier can continue with and that follow directly, so that `1ex` and `1e_1` are
    // one lexeme each, and the programmer gets one error for one mistake.
    //
    length += getRunLength(getRest(text, length), isIdentifierContinueByte);
    return ScannedExponent{length, false};
}

/// Report that the floating-point literal with the spelling `spelling`, at the start of
/// the text, has an exponent without digits.
///
static void reportMalformedExponent(UnownedStringSlice spelling, const ScanDiagnostics& diagnostics)
{
    diagnostics.report(Diagnostics::InvalidFloatingPointLiteralNumber{
        .number = spelling,
        .location = diagnostics.getRange(0, spelling.getLength())});
}

/// Scan the decimal integer literal or the decimal floating-point literal at the start
/// of `text`.
///
/// `text` must begin with a decimal digit.
///
static ScannedLexeme scanDecimalLiteral(UnownedStringSlice text, const ScanDiagnostics& diagnostics)
{
    // The productions are:
    //
    //     IntegerLiteral
    //         => DecimalDigits NumericLiteralSuffix?
    //
    //     FloatingPointLiteral
    //         => DecimalDigits `.` DecimalDigits Exponent? NumericLiteralSuffix?
    //         => DecimalDigits Exponent NumericLiteralSuffix?
    //
    // Every alternative begins with digits.
    //
    const Index integerDigitsLength = getDigitsLength(text, isDecimalDigitByte);
    SLANG_RELEASE_ASSERT(integerDigitsLength > 0);
    Index length = integerDigitsLength;
    LexemeKind kind = LexemeKind::IntegerLiteral;

    // A point is part of the literal only when a digit follows it. In `1.xyz` the point
    // is a member access, and in `1..n` it can begin a range.
    //
    if (getByteOrNUL(text, length) == '.' && isDecimalDigitByte(getByteOrNUL(text, length + 1)))
    {
        length += 1;
        length += getDigitsLength(getRest(text, length), isDecimalDigitByte);
        kind = LexemeKind::FloatingPointLiteral;
    }

    // An `e` or `E` directly after the digits always begins an exponent. A literal whose
    // exponent has no digits is malformed, and it takes no suffix, because the malformed
    // exponent covers the characters that a suffix would consist of.
    //
    const char exponentByte = getByteOrNUL(text, length);
    if (exponentByte == 'e' || exponentByte == 'E')
    {
        const ScannedExponent exponent = scanExponent(getRest(text, length));
        length += exponent.length;
        kind = LexemeKind::FloatingPointLiteral;
        if (!exponent.isWellFormed)
        {
            reportMalformedExponent(text.head(length), diagnostics);
            return ScannedLexeme{kind, text.head(length), true};
        }
    }

    length += getNumericLiteralSuffixLength(getRest(text, length));
    ScannedLexeme lexeme{kind, text.head(length)};

    // The language has no octal literals. An integer literal that begins with `0` and
    // goes on with another digit, or with a digit separator, is what C reads as an octal
    // literal, so we reject it instead of reading it as a decimal one. A floating-point
    // literal may begin with any number of zeros, as it may in C.
    //
    if (kind == LexemeKind::IntegerLiteral && text[0] == '0' && integerDigitsLength > 1)
    {
        diagnostics.report(Diagnostics::LeadingZeroInIntegerLiteral{
            .location = diagnostics.getRange(0, integerDigitsLength)});
        lexeme.isMalformed = true;
    }
    return lexeme;
}

/// Report that the character at `offset` of the text is not a digit of the radix `radix`.
///
/// The text can end at `offset`, and the message then names no character.
///
static void reportInvalidDigit(
    UnownedStringSlice text,
    Index offset,
    int radix,
    const ScanDiagnostics& diagnostics)
{
    // The message shows the character only when it is a printable ASCII character. Any
    // other character could be invisible in the message, or could be one byte of a longer
    // character.
    //
    String characterText;
    const char byte = getByteOrNUL(text, offset);
    if (byte >= 0x21 && byte <= 0x7E)
        characterText.appendChar(byte);
    diagnostics.report(offset, LexerDiagnosticInfos::invalidDigitForBase, characterText, radix);
}

/// Scan the hexadecimal integer literal or the hexadecimal floating-point literal at the
/// start of `text`.
///
/// `text` must begin with `0x` or with `0X`.
///
static ScannedLexeme scanHexadecimalLiteral(
    UnownedStringSlice text,
    const ScanDiagnostics& diagnostics)
{
    // The productions are:
    //
    //     IntegerLiteral
    //         => `0` [xX] HexadecimalDigits NumericLiteralSuffix?
    //
    //     FloatingPointLiteral
    //         => `0` [xX] HexadecimalDigits (`.` HexadecimalDigits)? BinaryExponent
    //         NumericLiteralSuffix?
    //
    // The prefix `0x` commits the scanner to a hexadecimal literal. A prefix without a
    // digit after it is a malformed literal, and not the literal `0` with the suffix `x`,
    // which is what the productions alone would make of it.
    //
    Index length = 2;
    const Index integerDigitsLength =
        getDigitsLength(getRest(text, length), isHexadecimalDigitByte);
    if (integerDigitsLength == 0)
    {
        reportInvalidDigit(text, length, 16, diagnostics);
        length += getNumericLiteralSuffixLength(getRest(text, length));
        return ScannedLexeme{LexemeKind::IntegerLiteral, text.head(length), true};
    }
    length += integerDigitsLength;
    LexemeKind kind = LexemeKind::IntegerLiteral;

    // A fraction is part of the literal only when a binary exponent follows it, because
    // a hexadecimal floating-point literal requires its exponent. In `0xFF.abs` the point
    // is therefore a member access, although `abs` begins with hexadecimal digits.
    //
    if (getByteOrNUL(text, length) == '.')
    {
        const Index fractionDigitsLength =
            getDigitsLength(getRest(text, length + 1), isHexadecimalDigitByte);
        const char byteAfterFraction = getByteOrNUL(text, length + 1 + fractionDigitsLength);
        const bool isExponentAfterFraction = byteAfterFraction == 'p' || byteAfterFraction == 'P';
        if (fractionDigitsLength > 0 && isExponentAfterFraction)
            length += 1 + fractionDigitsLength;
    }

    // A `p` or `P` directly after the digits always begins a binary exponent, as an `e`
    // does in a decimal literal, and a literal whose exponent has no digits is malformed
    // in the same way.
    //
    const char exponentByte = getByteOrNUL(text, length);
    if (exponentByte == 'p' || exponentByte == 'P')
    {
        const ScannedExponent exponent = scanExponent(getRest(text, length));
        length += exponent.length;
        kind = LexemeKind::FloatingPointLiteral;
        if (!exponent.isWellFormed)
        {
            reportMalformedExponent(text.head(length), diagnostics);
            return ScannedLexeme{kind, text.head(length), true};
        }
    }

    length += getNumericLiteralSuffixLength(getRest(text, length));
    return ScannedLexeme{kind, text.head(length)};
}

/// Scan the binary integer literal at the start of `text`.
///
/// `text` must begin with `0b` or with `0B`.
///
static ScannedLexeme scanBinaryLiteral(UnownedStringSlice text, const ScanDiagnostics& diagnostics)
{
    // The production is:
    //
    //     IntegerLiteral
    //         => `0` [bB] BinaryDigits NumericLiteralSuffix?
    //
    // The prefix `0b` commits the scanner to a binary literal, as `0x` commits it to a
    // hexadecimal one. We take the run of decimal digits after the prefix as the digits
    // of the literal, and not only the binary digits, so that `0b12` is one malformed
    // literal, and not the literal `0b1` with the literal `2` after it.
    //
    Index length = 2;
    const Index digitsLength = getDigitsLength(getRest(text, length), isDecimalDigitByte);
    bool isMalformed = false;
    if (digitsLength == 0)
    {
        reportInvalidDigit(text, length, 2, diagnostics);
        isMalformed = true;
    }

    // We report the first digit that is not a binary digit, and no further one, so that
    // one literal gets one error.
    //
    for (Index digitIndex = 0; digitIndex < digitsLength; ++digitIndex)
    {
        const char digitByte = text[length + digitIndex];
        if (digitByte == '0' || digitByte == '1' || digitByte == '_')
            continue;
        reportInvalidDigit(text, length + digitIndex, 2, diagnostics);
        isMalformed = true;
        break;
    }
    length += digitsLength;

    length += getNumericLiteralSuffixLength(getRest(text, length));
    return ScannedLexeme{LexemeKind::IntegerLiteral, text.head(length), isMalformed};
}

/// Does `text` begin with the prefix of a radix: a `0`, and then `lowerCaseLetter` in
/// either case?
///
static bool doesBeginWithRadixPrefix(UnownedStringSlice text, char lowerCaseLetter)
{
    if (getByteOrNUL(text, 0) != '0')
        return false;
    const char letterByte = getByteOrNUL(text, 1);
    if (letterByte == lowerCaseLetter)
        return true;
    return letterByte == lowerCaseLetter - 'a' + 'A';
}

/// Scan the numeric literal at the start of `text`.
///
/// `text` must begin with a decimal digit.
///
static ScannedLexeme scanNumericLiteral(UnownedStringSlice text, const ScanDiagnostics& diagnostics)
{
    if (doesBeginWithRadixPrefix(text, 'x'))
        return scanHexadecimalLiteral(text, diagnostics);
    if (doesBeginWithRadixPrefix(text, 'b'))
        return scanBinaryLiteral(text, diagnostics);
    return scanDecimalLiteral(text, diagnostics);
}

//
// ## Text Literals
//

namespace
{

/// An escape sequence of a text literal, as `scanEscapeSequence` found it.
///
struct ScannedEscapeSequence
{
    /// The number of bytes that the escape sequence covers, which is at least 1.
    ///
    Index length;

    /// Does the escape sequence match a production of `EscapeSequence`, and name a
    /// character?
    ///
    bool isWellFormed;
};

} // namespace

/// Is `byte` one of the characters that, after a backslash, make an escape sequence of
/// two characters?
///
static bool isSimpleEscapeByte(char byte)
{
    switch (byte)
    {
    case 'n':
    case 'r':
    case 't':
    case '0':
    case '\\':
    case '\'':
    case '"':
        return true;
    default:
        return false;
    }
}

/// Scan the escape sequence that begins at `escapeOffset` of `text`, where `text` has a
/// backslash.
///
/// The function reports an escape sequence that is not well formed.
///
static ScannedEscapeSequence scanEscapeSequence(
    UnownedStringSlice text,
    Index escapeOffset,
    const ScanDiagnostics& diagnostics)
{
    // The productions are:
    //
    //     EscapeSequence
    //         => `\` [nrt0\\'"]
    //         => `\` `x` [0-9A-Fa-f] [0-9A-Fa-f]
    //         => `\` `u` `{` [0-9A-Fa-f]+ `}`
    //
    // The character after the backslash decides the alternative.
    //
    const UnownedStringSlice escapeText = getRest(text, escapeOffset);
    const char selectorByte = getByteOrNUL(escapeText, 1);
    if (isSimpleEscapeByte(selectorByte))
        return ScannedEscapeSequence{2, true};

    // The alternative for `\x` takes exactly two hexadecimal digits. Where fewer follow,
    // the malformed escape sequence covers those that do.
    //
    if (selectorByte == 'x')
    {
        const Index digitCount =
            getRunLength(getRest(escapeText, 2).head(2), isHexadecimalDigitByte);
        if (digitCount == 2)
            return ScannedEscapeSequence{4, true};
        diagnostics.report(escapeOffset, LexerDiagnosticInfos::invalidUnicodeStringEscape, "x", 2);
        return ScannedEscapeSequence{2 + digitCount, false};
    }

    // The alternative for `\u` takes the scalar value of a character, as hexadecimal
    // digits between curly braces.
    //
    if (selectorByte == 'u')
    {
        // Where the braces or the digits are missing, the malformed escape sequence
        // covers what there is of them.
        //
        Index length = 2;
        Index digitCount = 0;
        bool hasClosingBrace = false;
        if (getByteOrNUL(escapeText, length) == '{')
        {
            ++length;
            digitCount = getRunLength(getRest(escapeText, length), isHexadecimalDigitByte);
            length += digitCount;
            hasClosingBrace = getByteOrNUL(escapeText, length) == '}';
            if (hasClosingBrace)
                ++length;
        }
        if (digitCount == 0 || !hasClosingBrace)
        {
            diagnostics.report(
                escapeOffset,
                LexerDiagnosticInfos::invalidStringEscape,
                escapeText.head(length));
            return ScannedEscapeSequence{length, false};
        }

        // The production bounds neither the number of the digits nor the value that they
        // give, and the value has to be a Unicode scalar value. Eight digits are the most
        // that fit the 32 bits in which we compute the value, and no scalar value needs
        // more than six, so we reject a longer run of digits before we compute anything.
        //
        if (digitCount > 8)
        {
            diagnostics.report(
                escapeOffset,
                LexerDiagnosticInfos::invalidStringEscape,
                escapeText.head(length));
            return ScannedEscapeSequence{length, false};
        }
        const UnownedStringSlice digits = escapeText.subString(3, digitCount);
        Char32 codePoint = 0;
        for (const char digitByte : digits)
        {
            Char32 digitValue = Char32(digitByte - '0');
            if (digitByte >= 'a')
                digitValue = Char32(digitByte - 'a' + 10);
            else if (digitByte >= 'A')
                digitValue = Char32(digitByte - 'A' + 10);
            codePoint = codePoint * 16 + digitValue;
        }
        if (!isUnicodeScalarValue(codePoint))
        {
            diagnostics.report(
                escapeOffset,
                LexerDiagnosticInfos::outOfRangeCodePointForUtf8,
                String(uint32_t(codePoint)),
                digits);
            return ScannedEscapeSequence{length, false};
        }
        return ScannedEscapeSequence{length, true};
    }

    // When execution reaches this point, the character after the backslash begins no
    // escape sequence. The malformed escape sequence covers that character, so that the
    // scan of the literal does not take it for a closing quotation mark. A backslash at
    // the end of the text or of the line is alone, so that the scan of the literal finds
    // that end.
    //
    if (escapeText.getLength() < 2 || isLineBreakStartByte(selectorByte))
    {
        diagnostics.report(escapeOffset, LexerDiagnosticInfos::invalidStringEscape, "\\");
        return ScannedEscapeSequence{1, false};
    }
    const Index length = 1 + decodeCharacter(getRest(escapeText, 1)).byteCount;
    diagnostics.report(
        escapeOffset,
        LexerDiagnosticInfos::invalidStringEscape,
        escapeText.head(length));
    return ScannedEscapeSequence{length, false};
}

namespace
{

/// A text literal, as `scanTextLiteralItems` found it.
///
struct ScannedTextLiteral
{
    /// The number of bytes that the literal covers, with its quotation marks.
    ///
    Index length;

    /// The number of items between the quotation marks: characters and escape sequences.
    ///
    Index itemCount;

    /// Did the function report an error about the literal?
    ///
    bool isMalformed;
};

} // namespace

/// Scan the text literal at the start of `text`, which `quoteByte` begins and ends.
///
/// `text` must begin with `quoteByte`, which is a quotation mark or an apostrophe.
///
static ScannedTextLiteral scanTextLiteralItems(
    UnownedStringSlice text,
    char quoteByte,
    const ScanDiagnostics& diagnostics)
{
    // The productions for a string literal are:
    //
    //     StringLiteral => `"` StringLiteralItem* `"`
    //
    //     StringLiteralItem
    //         => UnicodeScalar - (`"` | `\` | LineBreak)
    //         => EscapeSequence
    //
    // The productions for a character literal have an apostrophe in place of each
    // quotation mark. They allow exactly one item, which the caller checks, so that a
    // literal with another number of items is still one lexeme.
    //
    SLANG_RELEASE_ASSERT(getByteOrNUL(text, 0) == quoteByte);
    ScannedTextLiteral literal{1, 0, false};
    for (;;)
    {
        // A text literal does not span lines. A literal that the end of its line or the
        // end of the text cuts short is malformed, and it covers the text up to that end,
        // so that the scanner goes on with the next line.
        //
        if (literal.length >= text.getLength())
        {
            diagnostics.report(0, LexerDiagnosticInfos::endOfFileInLiteral);
            literal.isMalformed = true;
            return literal;
        }
        const char byte = text[literal.length];
        if (isLineBreakStartByte(byte))
        {
            diagnostics.report(0, LexerDiagnosticInfos::newlineInLiteral);
            literal.isMalformed = true;
            return literal;
        }

        if (byte == quoteByte)
        {
            literal.length += 1;
            return literal;
        }

        if (byte == '\\')
        {
            const ScannedEscapeSequence escapeSequence =
                scanEscapeSequence(text, literal.length, diagnostics);
            literal.length += escapeSequence.length;
            literal.itemCount += 1;
            if (!escapeSequence.isWellFormed)
                literal.isMalformed = true;
            continue;
        }

        // Any other character is an item. We decode it so that a character outside ASCII
        // counts as one item, however many bytes it has.
        //
        literal.length += decodeCharacter(getRest(text, literal.length)).byteCount;
        literal.itemCount += 1;
    }
}

/// Scan the string literal at the start of `text`.
///
/// `text` must begin with a quotation mark.
///
static ScannedLexeme scanStringLiteral(UnownedStringSlice text, const ScanDiagnostics& diagnostics)
{
    const ScannedTextLiteral literal = scanTextLiteralItems(text, '"', diagnostics);
    return ScannedLexeme{LexemeKind::StringLiteral, text.head(literal.length), literal.isMalformed};
}

/// Scan the character literal at the start of `text`.
///
/// `text` must begin with an apostrophe.
///
static ScannedLexeme scanCharacterLiteral(
    UnownedStringSlice text,
    const ScanDiagnostics& diagnostics)
{
    // The production is:
    //
    //     CharacterLiteral => `'` CharacterLiteralItem `'`
    //
    // A literal with no item, or with more than one, is malformed. We report that only
    // for a literal that has no other error, because another error can change the number
    // of items.
    //
    ScannedTextLiteral literal = scanTextLiteralItems(text, '\'', diagnostics);
    if (!literal.isMalformed && literal.itemCount != 1)
    {
        diagnostics.report(0, LexerDiagnosticInfos::illegalCharacterLiteral);
        literal.isMalformed = true;
    }
    return ScannedLexeme{
        LexemeKind::CharacterLiteral,
        text.head(literal.length),
        literal.isMalformed};
}

//
// ## Punctuation and Operators
//

namespace
{

/// The fixed spelling of a lexeme kind that the scanner scans by its spelling.
///
struct FixedSpelling
{
    /// The characters of the spelling, with a NUL byte after the last of them.
    ///
    const char* characters;

    /// The number of characters of the spelling.
    ///
    Index length;

    /// The lexeme kind whose lexemes have the spelling.
    ///
    LexemeKind kind;
};

// clang-format off
/// The fixed spellings of the lexeme kinds that the schema
/// `slang-remastered-lexeme-defs.lua` says the scanner scans by their spelling.
///
/// A longer spelling comes before every shorter one.
///
constexpr FixedSpelling kFixedSpellings[] = {
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/lexer/slang-remastered-lexeme-defs.lua")
% for _, kind in ipairs(schema.fixedSpellings) do
    {"$(kind.spelling)", $(#kind.spelling), LexemeKind::$(kind.name)},
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/lexer/slang-remastered-scanner.cpp.fiddle"
#endif // FIDDLE END
};
// clang-format on

} // namespace

/// Try to scan the punctuation or the operator at the start of `text`.
///
/// Returns `true` when `text` begins with a fixed spelling, and then stores the lexeme
/// in `outLexeme`. Returns `false` otherwise, and then leaves `outLexeme` as it was.
///
static bool tryScanPunctuationOrOperator(UnownedStringSlice text, ScannedLexeme& outLexeme)
{
    // Each alternative of the productions `Punctuation` and `Operator` is one spelling.
    // Where a text begins with more than one of them, the lexeme is the longest. A longer
    // spelling comes before every shorter one in the table, so the lexeme is the first
    // spelling of the table that the text begins with.
    //
    for (const FixedSpelling& fixedSpelling : kFixedSpellings)
    {
        const UnownedStringSlice spelling(fixedSpelling.characters, fixedSpelling.length);
        if (!text.startsWith(spelling))
            continue;

        outLexeme = ScannedLexeme{fixedSpelling.kind, text.head(fixedSpelling.length)};
        return true;
    }
    return false;
}

//
// ## The Language Directive
//

/// Is `byte` a character of a word of a directive?
///
static bool isDirectiveWordByte(char byte)
{
    // The production is:
    //
    //     DirectiveWord => [A-Za-z0-9_]+
    //
    // Those are the characters that an identifier can continue with.
    //
    return isIdentifierContinueByte(byte);
}

/// Scan the lexeme at the start of `text` that a `#` begins and that is no language
/// directive, and report it.
///
/// `text` must begin with `#`.
///
static ScannedLexeme scanMisplacedNumberSign(
    UnownedStringSlice text,
    const ScanDiagnostics& diagnostics)
{
    // The language has no `#` token and no preprocessor: a `#` begins the language
    // directive, at the one place where a source unit can have it, and is an error
    // anywhere else. The invalid lexeme covers the word that follows the `#` directly, so
    // that a directive of another language, such as `#include`, gets one error that names
    // it.
    //
    const UnownedStringSlice word =
        getRest(text, 1).head(getRunLength(getRest(text, 1), isDirectiveWordByte));
    const UnownedStringSlice spelling = text.head(1 + word.getLength());
    const SourceRange range = diagnostics.getRange(0, spelling.getLength());

    if (word.getLength() == 0)
        diagnostics.report(0, LexerDiagnosticInfos::illegalCharacterPrint, "#");
    else if (word == UnownedStringSlice::fromLiteral("language"))
        diagnostics.report(Diagnostics::MisplacedLanguageDirective{.location = range});
    else
        diagnostics.report(
            Diagnostics::UnknownPreprocessorDirective{.directive = word, .location = range});

    return ScannedLexeme{LexemeKind::Invalid, spelling, true};
}

ScannedLexeme scanLanguageDirective(
    UnownedStringSlice text,
    SourceLoc textLoc,
    DiagnosticSink* sink)
{
    // The productions are:
    //
    //     LanguageDirective => `#language` (HorizontalSpace DirectiveWord)+
    //
    //     DirectiveWord => [A-Za-z0-9_]+
    //
    // We scan the words one at a time, and keep the range of each of the first two,
    // which name the language and its version.
    //
    SLANG_RELEASE_ASSERT(sink);
    const ScanDiagnostics diagnostics{textLoc, sink};
    const UnownedStringSlice directiveName = UnownedStringSlice::fromLiteral("language");
    SLANG_RELEASE_ASSERT(text.startsWith(UnownedStringSlice::fromLiteral("#language")));

    Index length = 1 + directiveName.getLength();
    Index wordCount = 0;
    UnownedStringSlice words[2];
    Index wordOffsets[2] = {length, length};
    for (;;)
    {
        const Index spaceLength = getRunLength(getRest(text, length), isHorizontalSpaceByte);
        const Index wordOffset = length + spaceLength;
        const Index wordLength = getRunLength(getRest(text, wordOffset), isDirectiveWordByte);
        if (spaceLength == 0 || wordLength == 0)
            break;

        if (wordCount < 2)
        {
            words[wordCount] = text.subString(wordOffset, wordLength);
            wordOffsets[wordCount] = wordOffset;
        }
        ++wordCount;
        length = wordOffset + wordLength;
    }
    ScannedLexeme lexeme{LexemeKind::LanguageDirective, text.head(length)};

    // This front end implements one language in one version, which the words `slang` and
    // `remastered` name. We report the first place at which the directive departs from
    // those words. A directive that names another language or version is not an error of
    // form, so we add a note that says what this front end implements.
    //
    const UnownedStringSlice expectedWords[2] = {
        UnownedStringSlice::fromLiteral("slang"),
        UnownedStringSlice::fromLiteral("remastered")};
    for (Index wordIndex = 0; wordIndex < 2; ++wordIndex)
    {
        const SourceRange wordRange = diagnostics.getRange(
            wordOffsets[wordIndex],
            wordOffsets[wordIndex] + words[wordIndex].getLength());
        if (wordIndex >= wordCount)
        {
            diagnostics.report(Diagnostics::ExpectedTokenInPreprocessorDirective{
                .expectedToken = expectedWords[wordIndex],
                .directive = directiveName,
                .location = diagnostics.getRange(length, length)});
            lexeme.isMalformed = true;
            return lexeme;
        }
        if (words[wordIndex] == expectedWords[wordIndex])
            continue;

        if (wordIndex == 0)
            diagnostics.report(
                Diagnostics::UnknownLanguage{.language = words[0], .location = wordRange});
        else
            diagnostics.report(
                Diagnostics::UnknownLanguageVersion{.version = words[1], .location = wordRange});
        diagnostics.report(Diagnostics::LanguageImplementedByFrontEnd{.location = wordRange});
        lexeme.isMalformed = true;
        return lexeme;
    }

    // After the last word, the line may hold horizontal whitespace and a line comment,
    // and nothing else. A third word is part of the lexeme, and it is also something else
    // on the line, so one test covers both: what follows the second word, after
    // horizontal whitespace, has to be the end of the line or a line comment.
    //
    const Index secondWordEndOffset = wordOffsets[1] + words[1].getLength();
    const UnownedStringSlice textAfterWords = getRest(text, secondWordEndOffset);
    const Index restOffset = getRunLength(textAfterWords, isHorizontalSpaceByte);
    const UnownedStringSlice rest = getRest(textAfterWords, restOffset);
    if (rest.getLength() == 0)
        return lexeme;
    if (isLineBreakStartByte(rest[0]))
        return lexeme;
    if (rest.startsWith(UnownedStringSlice::fromLiteral("//")))
        return lexeme;

    const Index unexpectedOffset = secondWordEndOffset + restOffset;
    diagnostics.report(Diagnostics::UnexpectedTokensAfterDirective{
        .directive = directiveName,
        .location = diagnostics.getRange(unexpectedOffset, unexpectedOffset)});
    lexeme.isMalformed = true;
    return lexeme;
}

//
// ## Characters That Begin No Lexeme
//

/// Scan the character at the start of `text`, which begins no lexeme of the lexical
/// grammar, as an invalid lexeme, and report it.
///
/// `text` must not be empty.
///
static ScannedLexeme scanInvalidCharacter(
    UnownedStringSlice text,
    const ScanDiagnostics& diagnostics)
{
    // The invalid lexeme is one character, and no more, because the character after it
    // can begin a lexeme of the grammar. Bytes that are the encoding of no character make
    // one invalid lexeme as well. We report nothing for them, because `lexSourceUnit`
    // reports every such sequence of bytes of a source unit before it scans.
    //
    const DecodedCharacter character = decodeCharacter(text);
    const UnownedStringSlice spelling = text.head(character.byteCount);
    const ScannedLexeme lexeme{LexemeKind::Invalid, spelling, true};
    if (!character.isWellFormed)
        return lexeme;

    // A printable ASCII character can stand in the message as it is. Every other
    // character could be invisible in the message, or could change how a terminal shows
    // the message, so the message gives its scalar value in hexadecimal.
    //
    if (character.scalarValue >= 0x21 && character.scalarValue <= 0x7E)
    {
        diagnostics.report(0, LexerDiagnosticInfos::illegalCharacterPrint, spelling);
        return lexeme;
    }
    diagnostics.report(
        0,
        LexerDiagnosticInfos::illegalCharacterHex,
        String(uint32_t(character.scalarValue), 16));
    return lexeme;
}

//
// ## Finding the Function That Scans a Lexeme
//

ScannedLexeme scanLexeme(UnownedStringSlice text, SourceLoc textLoc, DiagnosticSink* sink)
{
    SLANG_RELEASE_ASSERT(text.getLength() > 0);
    SLANG_RELEASE_ASSERT(sink);
    const ScanDiagnostics diagnostics{textLoc, sink};

    // We find the function from the first bytes of `text`. The tests are in the order in
    // which the lexical grammar gives the productions: trivia, identifiers, literals, and
    // then punctuation and operators.
    //
    // The order matters for one pair of tests. A text that begins with `//` or with `/*`
    // begins with a comment, and it also begins with the fixed spelling of the operator
    // `/`. The specification says that such a text begins with the comment, so the tests
    // for comments come before the search for a fixed spelling.
    //
    const char firstByte = text[0];
    if (isHorizontalSpaceByte(firstByte))
        return scanHorizontalSpace(text);
    if (isLineBreakStartByte(firstByte))
        return scanLineBreak(text);
    if (text.startsWith(UnownedStringSlice::fromLiteral("//")))
        return scanLineOrDocLineComment(text);
    if (text.startsWith(UnownedStringSlice::fromLiteral("/*")))
        return scanBlockOrDocBlockComment(text, diagnostics);
    if (isIdentifierStartByte(firstByte))
        return scanIdentifierOrUnderscore(text);
    if (isDecimalDigitByte(firstByte))
        return scanNumericLiteral(text, diagnostics);
    if (firstByte == '"')
        return scanStringLiteral(text, diagnostics);
    if (firstByte == '\'')
        return scanCharacterLiteral(text, diagnostics);

    ScannedLexeme punctuationOrOperator;
    if (tryScanPunctuationOrOperator(text, punctuationOrOperator))
        return punctuationOrOperator;

    // When execution reaches this point, `text` begins with no lexeme of the lexical
    // grammar that this function scans. A `#` is the one such character that can be part
    // of something that a programmer meant, so it has a function of its own.
    //
    if (firstByte == '#')
        return scanMisplacedNumberSign(text, diagnostics);
    return scanInvalidCharacter(text, diagnostics);
}

} // namespace SlangRemastered
