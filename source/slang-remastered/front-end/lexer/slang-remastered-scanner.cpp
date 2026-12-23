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
// - A function whose name begins with `scan` scans one lexeme, or one part of a lexeme,
//   from a text that begins as its doc comment requires. Where productions of the
//   grammar give the form of what the function scans, a comment in its body quotes them.
//   A function implements the productions of two kinds of lexeme when one lexeme can
//   match the productions of both, and it then decides the kind of the lexeme as the
//   specification says.
// - `scanLexeme` finds, from the first bytes of a text, the function that scans the
//   lexeme that the text begins with, and calls that function.
//
// The scanner takes a text to be in the UTF-8 encoding, in which an ASCII character is
// one byte, and no byte of a longer character has the value of an ASCII character. Every
// character that the lexical grammar names is an ASCII character, so the functions test
// one byte at a time. They decode a character only where they have to treat a character
// outside ASCII as one unit: as one item of a text literal, or as one invalid token.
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
    // The lexer reports to a sink that holds this many errors, and to no sink that holds
    // more.
    //
    static const int kMaxErrorCountOfSinkThatLexerReportsTo = 100;
    return sink->getErrorCount() <= kMaxErrorCountOfSinkThatLexerReportsTo;
}

namespace
{

/// Reports the diagnostics of the scanning functions about one text to a sink.
///
struct TextDiagnosticReporter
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
/// The function is for a caller that looks for particular characters, none of which is
/// the NUL character: such a caller compares the result with those characters, or passes
/// it to a predicate that accepts only them, and so treats the end of `text` like any
/// character that it does not look for, without a separate test for the end. A caller
/// for which a NUL character in the text means something other than the end of the text
/// must test for the end itself.
///
static char getByteOrNUL(UnownedStringSlice text, Index offset)
{
    if (offset >= text.getLength())
        return '\0';
    return text[offset];
}

/// Is `byte` a visible ASCII character: a printable ASCII character other than the space?
///
/// A message can show such a character as it is. Any other byte could be invisible in a
/// message, could change how a terminal shows the message, or could be one byte of a
/// longer character.
///
static bool isVisibleASCIIByte(char byte)
{
    return byte >= 0x21 && byte <= 0x7E;
}

//
// ## Whitespace
//
// The predicates of this section accept the characters that the productions of the
// specification name. `CharUtil`, in `source/core/slang-char-util.h`, has predicates
// that accept the same characters. The scanner has its own, so that what it accepts
// changes only with the chapter on lexical structure, and not with a utility that the
// fork inherited from the Slang project and that other code uses as well.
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

Index getLineBreakLength(UnownedStringSlice text)
{
    // The productions are:
    //
    //     LineBreak
    //         => `\n`
    //         => `\r`
    //         => `\r` `\n`
    //
    if (!isLineBreakStartByte(getByteOrNUL(text, 0)))
        return 0;

    // A carriage return with a line feed directly after it is one line break, and not
    // two. In every other case the line break is the first character alone. In
    // particular, a line feed with a carriage return after it is two line breaks.
    //
    if (text.startsWith(UnownedStringSlice::fromLiteral("\r\n")))
        return 2;
    return 1;
}

/// Scan the line break at the start of `text`.
///
/// `text` must begin with a line feed or with a carriage return.
///
static ScannedLexeme scanLineBreak(UnownedStringSlice text)
{
    const Index length = getLineBreakLength(text);
    SLANG_RELEASE_ASSERT(length > 0);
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
    const TextDiagnosticReporter& reporter)
{
    // The productions are:
    //
    //     BlockComment
    //         => `/*` BlockCommentContent `*/`
    //
    //     DocBlockComment
    //         => `/**` BlockCommentContent `*/`
    //
    // `BlockCommentContent` matches every sequence of characters that does not contain
    // `*/`, and no other, so the comment ends with the first `*/` after the `/*` that
    // begins it. The search starts after that `/*`, because the asterisk of `/*/` does
    // not end the comment.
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
        // suggests that the programmer expected nesting, so we warn about it. The
        // asterisk of the `/*` can also begin the `*/` that ends the comment, as in
        // `/* a /*/`. The programmer then wrote the end of the comment, and no second
        // beginning, so we do not warn. We go on with the asterisk in either case, and
        // not with the byte after it, so that the next iteration finds that `*/`.
        //
        if (byte != '/' || nextByte != '*')
            continue;
        if (getByteOrNUL(text, offset + 2) == '/')
            continue;
        reporter.report(Diagnostics::BlockCommentStartInBlockComment{
            .location = reporter.getRange(offset, offset + 2)});
    }

    // When execution reaches this point, the text holds no `*/` that ends the comment.
    // The malformed lexeme covers the rest of the text, because nothing says where the
    // programmer meant the comment to end.
    //
    reporter.report(Diagnostics::UnterminatedBlockComment{.location = reporter.getRange(0, 2)});
    return ScannedLexeme{.kind = kind, .spelling = text, .isMalformed = true};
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
    //     Identifier => IdentifierStart IdentifierContinue*
    //
    //     Punctuation => `_`
    //
    // The lexeme is the longest sequence that the production `Identifier` matches. Every
    // `IdentifierStart` is an `IdentifierContinue`, so that sequence is the run of
    // characters that an identifier can continue with. The chapter makes one exception to
    // the production: a sequence that is exactly `_` is the punctuation.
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
    // The productions for the digits of the three radixes have one shape, which the
    // production for decimal digits shows:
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

    const Index digitsLength = getDigitsLength(text.tail(length), isDecimalDigitByte);
    if (digitsLength > 0)
        return ScannedExponent{.length = length + digitsLength, .isWellFormed = true};

    // The letter always begins an exponent, so an exponent without digits is an error,
    // and not the start of a suffix. The malformed exponent covers the characters that an
    // identifier can continue with and that follow directly, so that `1ex` and `1e_1` are
    // one lexeme each, and the programmer gets one error for one mistake.
    //
    length += getRunLength(text.tail(length), isIdentifierContinueByte);
    return ScannedExponent{.length = length, .isWellFormed = false};
}

/// Report that the floating-point literal with the spelling `spelling`, at the start of
/// the text, has an exponent without digits.
///
static void reportMalformedExponent(
    UnownedStringSlice spelling,
    const TextDiagnosticReporter& reporter)
{
    reporter.report(Diagnostics::InvalidFloatingPointLiteralNumber{
        .number = spelling,
        .location = reporter.getRange(0, spelling.getLength())});
}

/// Do `digits`, the digits that a decimal integer literal begins with, have the form of
/// an octal literal of C: a `0`, and at least one more digit or digit separator?
///
static bool doDigitsHaveFormOfOctalLiteral(UnownedStringSlice digits)
{
    if (digits.getLength() < 2)
        return false;
    return digits[0] == '0';
}

/// Scan the decimal integer literal or the decimal floating-point literal at the start
/// of `text`.
///
/// `text` must begin with a decimal digit.
///
static ScannedLexeme scanDecimalLiteral(
    UnownedStringSlice text,
    const TextDiagnosticReporter& reporter)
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
    // is a member access, and it is a token of its own.
    //
    const bool isPointNext = getByteOrNUL(text, length) == '.';
    if (isPointNext && isDecimalDigitByte(getByteOrNUL(text, length + 1)))
    {
        length += 1;
        length += getDigitsLength(text.tail(length), isDecimalDigitByte);
        kind = LexemeKind::FloatingPointLiteral;
    }

    // An `e` or `E` directly after the digits always begins an exponent. A literal whose
    // exponent has no digits is malformed, and it takes no suffix, because the malformed
    // exponent covers the characters that a suffix would consist of.
    //
    const char exponentByte = getByteOrNUL(text, length);
    if (exponentByte == 'e' || exponentByte == 'E')
    {
        const ScannedExponent exponent = scanExponent(text.tail(length));
        length += exponent.length;
        kind = LexemeKind::FloatingPointLiteral;
        if (!exponent.isWellFormed)
        {
            reportMalformedExponent(text.head(length), reporter);
            return ScannedLexeme{.kind = kind, .spelling = text.head(length), .isMalformed = true};
        }
    }

    length += getNumericLiteralSuffixLength(text.tail(length));
    ScannedLexeme lexeme{kind, text.head(length)};

    // The language has no octal literals. An integer literal that begins with `0` and
    // goes on with another digit, or with a digit separator, is what C reads as an octal
    // literal, so we reject it instead of reading it as a decimal one. A floating-point
    // literal may begin with any number of zeros, as it may in C.
    //
    const UnownedStringSlice integerDigits = text.head(integerDigitsLength);
    if (kind == LexemeKind::IntegerLiteral && doDigitsHaveFormOfOctalLiteral(integerDigits))
    {
        reporter.report(Diagnostics::LeadingZeroInIntegerLiteral{
            .location = reporter.getRange(0, integerDigitsLength)});
        lexeme.isMalformed = true;
    }
    return lexeme;
}

/// Report that the decimal digit at `offset` of `text` is not a digit of the radix
/// `radix`.
///
static void reportInvalidDigit(
    UnownedStringSlice text,
    Index offset,
    int radix,
    const TextDiagnosticReporter& reporter)
{
    SLANG_RELEASE_ASSERT(isDecimalDigitByte(getByteOrNUL(text, offset)));
    reporter.report(
        offset,
        LexerDiagnosticInfos::invalidDigitForBase,
        text.subString(offset, 1),
        radix);
}

/// Report that no digit of the radix `radix` follows the radix specifier that `text`
/// begins with, which is two characters long.
///
static void reportMissingDigits(
    UnownedStringSlice text,
    int radix,
    const TextDiagnosticReporter& reporter)
{
    reporter.report(Diagnostics::MissingDigitsInIntegerLiteral{
        .radix = String(radix),
        .radixSpecifier = text.head(2),
        .location = reporter.getRange(0, 2)});
}

/// Scan the hexadecimal integer literal or the hexadecimal floating-point literal at the
/// start of `text`.
///
/// `text` must begin with `0x` or with `0X`.
///
static ScannedLexeme scanHexadecimalLiteral(
    UnownedStringSlice text,
    const TextDiagnosticReporter& reporter)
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
    // The radix specifier `0x` commits the scanner to a hexadecimal literal. A radix
    // specifier without a digit after it is a malformed literal, and not the literal `0`
    // with the suffix `x`, which is what the productions alone would make of it. The
    // malformed literal covers the characters that an identifier can continue with and
    // that follow the radix specifier directly, as a malformed exponent does.
    //
    Index length = 2;
    const Index integerDigitsLength = getDigitsLength(text.tail(length), isHexadecimalDigitByte);
    if (integerDigitsLength == 0)
    {
        reportMissingDigits(text, 16, reporter);
        length += getRunLength(text.tail(length), isIdentifierContinueByte);
        return ScannedLexeme{
            .kind = LexemeKind::IntegerLiteral,
            .spelling = text.head(length),
            .isMalformed = true};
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
            getDigitsLength(text.tail(length + 1), isHexadecimalDigitByte);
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
        const ScannedExponent exponent = scanExponent(text.tail(length));
        length += exponent.length;
        kind = LexemeKind::FloatingPointLiteral;
        if (!exponent.isWellFormed)
        {
            reportMalformedExponent(text.head(length), reporter);
            return ScannedLexeme{.kind = kind, .spelling = text.head(length), .isMalformed = true};
        }
    }

    length += getNumericLiteralSuffixLength(text.tail(length));
    return ScannedLexeme{kind, text.head(length)};
}

/// Is `byte` a binary digit or a digit separator?
///
static bool isBinaryDigitOrSeparatorByte(char byte)
{
    if (byte == '_')
        return true;
    return byte == '0' || byte == '1';
}

/// Scan the binary integer literal at the start of `text`.
///
/// `text` must begin with `0b` or with `0B`.
///
static ScannedLexeme scanBinaryLiteral(
    UnownedStringSlice text,
    const TextDiagnosticReporter& reporter)
{
    // The production is:
    //
    //     IntegerLiteral
    //         => `0` [bB] BinaryDigits NumericLiteralSuffix?
    //
    // The radix specifier `0b` commits the scanner to a binary literal, as `0x` commits
    // it to a hexadecimal one, and a radix specifier without a digit after it is
    // malformed in the same way.
    //
    // We take the run of decimal digits after the radix specifier as the digits of the
    // literal, and not only the binary digits, so that `0b12` is one malformed literal,
    // and not the literal `0b1` with the literal `2` after it.
    //
    Index length = 2;
    const Index digitsLength = getDigitsLength(text.tail(length), isDecimalDigitByte);
    if (digitsLength == 0)
    {
        reportMissingDigits(text, 2, reporter);
        length += getRunLength(text.tail(length), isIdentifierContinueByte);
        return ScannedLexeme{
            .kind = LexemeKind::IntegerLiteral,
            .spelling = text.head(length),
            .isMalformed = true};
    }

    // We report the first digit that is not a binary digit, and no further one, so that
    // one literal gets one error.
    //
    const Index binaryDigitsLength =
        getRunLength(text.subString(length, digitsLength), isBinaryDigitOrSeparatorByte);
    const bool isMalformed = binaryDigitsLength < digitsLength;
    if (isMalformed)
        reportInvalidDigit(text, length + binaryDigitsLength, 2, reporter);
    length += digitsLength;

    length += getNumericLiteralSuffixLength(text.tail(length));
    return ScannedLexeme{
        .kind = LexemeKind::IntegerLiteral,
        .spelling = text.head(length),
        .isMalformed = isMalformed};
}

/// Does `text` begin with a radix specifier: a `0`, and then `lowerCaseLetter` in either
/// case?
///
static bool doesBeginWithRadixSpecifier(UnownedStringSlice text, char lowerCaseLetter)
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
static ScannedLexeme scanNumericLiteral(
    UnownedStringSlice text,
    const TextDiagnosticReporter& reporter)
{
    // A radix specifier decides the radix of the literal, and the function for each radix
    // quotes its productions. A literal without a radix specifier is decimal.
    //
    if (doesBeginWithRadixSpecifier(text, 'x'))
        return scanHexadecimalLiteral(text, reporter);
    if (doesBeginWithRadixSpecifier(text, 'b'))
        return scanBinaryLiteral(text, reporter);
    return scanDecimalLiteral(text, reporter);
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

/// Get the value of the hexadecimal digit `digitByte`.
///
static Char32 getHexadecimalDigitValue(char digitByte)
{
    SLANG_RELEASE_ASSERT(isHexadecimalDigitByte(digitByte));
    if (digitByte >= 'a')
        return Char32(digitByte - 'a' + 10);
    if (digitByte >= 'A')
        return Char32(digitByte - 'A' + 10);
    return Char32(digitByte - '0');
}

/// Scan the escape sequence at the start of `escapeText`, which begins with `\x`, and
/// report it if it is not well formed.
///
/// `escapeOffset` is the offset of the escape sequence in the text of the reporter.
///
static ScannedEscapeSequence scanHexadecimalEscapeSequence(
    UnownedStringSlice escapeText,
    Index escapeOffset,
    const TextDiagnosticReporter& reporter)
{
    // The production is:
    //
    //     EscapeSequence => `\` `x` [0-9A-Fa-f] [0-9A-Fa-f]
    //
    // The escape sequence takes exactly two hexadecimal digits. Where fewer follow the
    // `x`, as at the end of the text, the malformed escape sequence covers those that do.
    //
    Index digitCount = 0;
    while (digitCount < 2)
    {
        if (!isHexadecimalDigitByte(getByteOrNUL(escapeText, 2 + digitCount)))
            break;
        ++digitCount;
    }
    if (digitCount == 2)
        return ScannedEscapeSequence{.length = 4, .isWellFormed = true};

    reporter.report(escapeOffset, LexerDiagnosticInfos::invalidUnicodeStringEscape, "x", 2);
    return ScannedEscapeSequence{.length = 2 + digitCount, .isWellFormed = false};
}

/// Scan the escape sequence at the start of `escapeText`, which begins with `\u`, and
/// report it if it is not well formed.
///
/// `escapeOffset` is the offset of the escape sequence in the text of the reporter.
///
static ScannedEscapeSequence scanUnicodeEscapeSequence(
    UnownedStringSlice escapeText,
    Index escapeOffset,
    const TextDiagnosticReporter& reporter)
{
    // The production is:
    //
    //     EscapeSequence => `\` `u` `{` [0-9A-Fa-f]+ `}`
    //
    // The digits give the scalar value of a character. Where the braces or the digits
    // are missing, the malformed escape sequence covers what there is of them.
    //
    Index length = 2;
    Index digitCount = 0;
    bool hasClosingBrace = false;
    if (getByteOrNUL(escapeText, length) == '{')
    {
        ++length;
        digitCount = getRunLength(escapeText.tail(length), isHexadecimalDigitByte);
        length += digitCount;
        hasClosingBrace = getByteOrNUL(escapeText, length) == '}';
        if (hasClosingBrace)
            ++length;
    }
    if (digitCount == 0 || !hasClosingBrace)
    {
        reporter.report(
            escapeOffset,
            LexerDiagnosticInfos::invalidStringEscape,
            escapeText.head(length));
        return ScannedEscapeSequence{.length = length, .isWellFormed = false};
    }

    // The production does not bound the number of the digits, so `\u{0000000041}` names
    // the character U+0041. We therefore cannot reject a long run of digits by its
    // length, and the value of a long run can exceed what a `Char32` holds. No scalar
    // value is greater than U+10FFFF, so we stop adding digits once the value is greater
    // than that: the value is then out of range whatever digits follow, and it stays
    // small enough to hold.
    //
    static const Char32 kMaxScalarValue = 0x10FFFF;
    const UnownedStringSlice digits = escapeText.subString(3, digitCount);
    Char32 codePoint = 0;
    for (const char digitByte : digits)
    {
        if (codePoint > kMaxScalarValue)
            break;
        codePoint = codePoint * 16 + getHexadecimalDigitValue(digitByte);
    }
    if (!isUnicodeScalarValue(codePoint))
    {
        reporter.report(
            escapeOffset,
            LexerDiagnosticInfos::invalidStringEscape,
            escapeText.head(length));
        return ScannedEscapeSequence{.length = length, .isWellFormed = false};
    }
    return ScannedEscapeSequence{.length = length, .isWellFormed = true};
}

/// Scan the escape sequence that begins at `escapeOffset` of `text`, where `text` has a
/// backslash, and report it if it is not well formed.
///
static ScannedEscapeSequence scanEscapeSequence(
    UnownedStringSlice text,
    Index escapeOffset,
    const TextDiagnosticReporter& reporter)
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
    const UnownedStringSlice escapeText = text.tail(escapeOffset);
    const char selectorByte = getByteOrNUL(escapeText, 1);
    if (isSimpleEscapeByte(selectorByte))
        return ScannedEscapeSequence{.length = 2, .isWellFormed = true};
    if (selectorByte == 'x')
        return scanHexadecimalEscapeSequence(escapeText, escapeOffset, reporter);
    if (selectorByte == 'u')
        return scanUnicodeEscapeSequence(escapeText, escapeOffset, reporter);

    // When execution reaches this point, the character after the backslash begins no
    // escape sequence. A backslash at the end of the text or of the line is a malformed
    // escape sequence by itself, so that the scan of the literal finds that end.
    //
    if (escapeText.getLength() < 2 || isLineBreakStartByte(selectorByte))
    {
        reporter.report(escapeOffset, LexerDiagnosticInfos::invalidStringEscape, "\\");
        return ScannedEscapeSequence{.length = 1, .isWellFormed = false};
    }

    // In every other case the malformed escape sequence covers the character after the
    // backslash, which is the escape sequence that the programmer wrote, so that the
    // message can name it and the character does not count as a further item of the
    // literal.
    //
    const Index length = 1 + decodeCharacter(escapeText.tail(1)).byteCount;
    reporter.report(
        escapeOffset,
        LexerDiagnosticInfos::invalidStringEscape,
        escapeText.head(length));
    return ScannedEscapeSequence{.length = length, .isWellFormed = false};
}

namespace
{

/// A text literal, as `scanTextLiteral` scanned it.
///
struct ScannedTextLiteral
{
    /// The number of bytes that the literal covers, with its quotation marks.
    ///
    Index length;

    /// The number of items between the quotation marks: characters and escape sequences.
    ///
    Index itemCount;

    /// Is the literal malformed, as `ScannedLexeme::isMalformed` defines the term?
    ///
    bool isMalformed;
};

} // namespace

/// Scan the text literal at the start of `text`, which `quoteByte` begins and ends.
///
/// `text` must begin with `quoteByte`, which is a quotation mark or an apostrophe.
///
static ScannedTextLiteral scanTextLiteral(
    UnownedStringSlice text,
    char quoteByte,
    const TextDiagnosticReporter& reporter)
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
    ScannedTextLiteral literal{.length = 1, .itemCount = 0, .isMalformed = false};
    for (;;)
    {
        // A text literal does not span lines. A literal that the end of its line or the
        // end of the text cuts short is malformed, and it covers the text up to that end,
        // so that the scanner goes on with the next line.
        //
        if (literal.length >= text.getLength())
        {
            reporter.report(0, LexerDiagnosticInfos::endOfFileInLiteral);
            literal.isMalformed = true;
            return literal;
        }
        const char byte = text[literal.length];
        if (isLineBreakStartByte(byte))
        {
            reporter.report(0, LexerDiagnosticInfos::newlineInLiteral);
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
                scanEscapeSequence(text, literal.length, reporter);
            literal.length += escapeSequence.length;
            literal.itemCount += 1;
            if (!escapeSequence.isWellFormed)
                literal.isMalformed = true;
            continue;
        }

        // Any other character is an item. We decode it so that a character outside ASCII
        // counts as one item, however many bytes it has.
        //
        literal.length += decodeCharacter(text.tail(literal.length)).byteCount;
        literal.itemCount += 1;
    }
}

/// Scan the string literal at the start of `text`.
///
/// `text` must begin with a quotation mark.
///
static ScannedLexeme scanStringLiteral(
    UnownedStringSlice text,
    const TextDiagnosticReporter& reporter)
{
    // `scanTextLiteral` quotes the productions, and a string literal can have any number
    // of items.
    //
    const ScannedTextLiteral literal = scanTextLiteral(text, '"', reporter);
    return ScannedLexeme{
        .kind = LexemeKind::StringLiteral,
        .spelling = text.head(literal.length),
        .isMalformed = literal.isMalformed};
}

/// Scan the character literal at the start of `text`.
///
/// `text` must begin with an apostrophe.
///
static ScannedLexeme scanCharacterLiteral(
    UnownedStringSlice text,
    const TextDiagnosticReporter& reporter)
{
    // The production is:
    //
    //     CharacterLiteral => `'` CharacterLiteralItem `'`
    //
    // A literal with no item, or with more than one, is malformed. We report that only
    // for a literal that has no other error, because another error can change the number
    // of items.
    //
    ScannedTextLiteral literal = scanTextLiteral(text, '\'', reporter);
    if (!literal.isMalformed && literal.itemCount != 1)
    {
        reporter.report(0, LexerDiagnosticInfos::illegalCharacterLiteral);
        literal.isMalformed = true;
    }
    return ScannedLexeme{
        .kind = LexemeKind::CharacterLiteral,
        .spelling = text.head(literal.length),
        .isMalformed = literal.isMalformed};
}

//
// ## Punctuation and Operators
//

namespace
{

/// The spelling of a lexeme kind that the scanner scans by its spelling.
///
struct ScannedSpelling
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
/// The spellings of the lexeme kinds that the schema `slang-remastered-lexeme-defs.lua`
/// says the scanner scans by their spelling.
///
/// A longer spelling comes before every shorter one.
///
constexpr ScannedSpelling kScannedSpellings[] = {
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/lexer/slang-remastered-lexeme-defs.lua")
% for _, kind in ipairs(schema.kindsScannedBySpelling) do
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
/// Returns `true` when `text` begins with a spelling of `kScannedSpellings`, and then
/// stores the lexeme in `outLexeme`. Returns `false` otherwise, and then leaves `outLexeme` as it
/// was.
///
static bool tryScanPunctuationOrOperator(UnownedStringSlice text, ScannedLexeme& outLexeme)
{
    // Each alternative of the productions `Punctuation` and `Operator` is one spelling.
    // Where a text begins with more than one of them, the lexeme is the longest. A longer
    // spelling comes before every shorter one in the table, so the lexeme is the first
    // spelling of the table that the text begins with.
    //
    for (const ScannedSpelling& scannedSpelling : kScannedSpellings)
    {
        const UnownedStringSlice spelling(scannedSpelling.characters, scannedSpelling.length);
        if (!text.startsWith(spelling))
            continue;

        outLexeme = ScannedLexeme{scannedSpelling.kind, text.head(scannedSpelling.length)};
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

/// Scan the invalid token at the start of `text` that a `#` begins, and report it.
///
/// `text` must begin with `#`.
///
static ScannedLexeme scanMisplacedNumberSign(
    UnownedStringSlice text,
    const TextDiagnosticReporter& reporter)
{
    // The language has no `#` token and no preprocessor: a `#` begins the language
    // directive, at the one place where a source unit can have it, and is an error
    // anywhere else. The invalid token covers the identifier that follows the `#`
    // directly, if there is one, so that a directive of another language, such as
    // `#include`, gets one error that names it. We find that identifier as the scanner
    // finds any other: it begins with a character that an identifier can begin with, so
    // the `1` of `#1` is not part of the invalid token.
    //
    Index wordLength = 0;
    if (isIdentifierStartByte(getByteOrNUL(text, 1)))
        wordLength = getRunLength(text.tail(1), isIdentifierContinueByte);
    const UnownedStringSlice word = text.subString(1, wordLength);
    const UnownedStringSlice spelling = text.head(1 + wordLength);
    const SourceRange range = reporter.getRange(0, spelling.getLength());

    if (wordLength == 0)
        reporter.report(0, LexerDiagnosticInfos::illegalCharacterPrint, "#");
    else if (word == UnownedStringSlice::fromLiteral("language"))
        reporter.report(Diagnostics::MisplacedLanguageDirective{.location = range});
    else
        reporter.report(Diagnostics::UnknownDirective{.directive = word, .location = range});

    return ScannedLexeme{.kind = LexemeKind::Invalid, .spelling = spelling, .isMalformed = true};
}

namespace
{

/// The words of a language directive, as `scanDirectiveWords` scanned them.
///
struct ScannedDirectiveWords
{
    /// The number of bytes from the `#` of the directive to the end of its last word.
    ///
    Index length;

    /// The number of words of the directive.
    ///
    Index wordCount = 0;

    /// The offsets in the text of the directive at which its first two words begin. The
    /// offset of a word that the directive does not have is `length`.
    ///
    Index wordOffsets[2];

    /// The first two words of the directive. A word that the directive does not have is
    /// empty.
    ///
    UnownedStringSlice words[2];
};

} // namespace

/// Scan the words of the language directive at the start of `text`.
///
/// `text` must begin with `#language`.
///
static ScannedDirectiveWords scanDirectiveWords(UnownedStringSlice text)
{
    // The productions are:
    //
    //     LanguageDirective => `#language` (HorizontalSpace DirectiveWord)*
    //
    //     DirectiveWord => [A-Za-z0-9_]+
    //
    // We scan the words one at a time, and keep the first two, which name the language
    // and its version. The directive ends after the last word that horizontal whitespace
    // precedes.
    //
    ScannedDirectiveWords result;
    result.length = UnownedStringSlice::fromLiteral("#language").getLength();
    for (;;)
    {
        const Index spaceLength = getRunLength(text.tail(result.length), isHorizontalSpaceByte);
        const Index wordOffset = result.length + spaceLength;
        const Index wordLength = getRunLength(text.tail(wordOffset), isDirectiveWordByte);
        if (spaceLength == 0 || wordLength == 0)
            break;

        if (result.wordCount < 2)
        {
            result.words[result.wordCount] = text.subString(wordOffset, wordLength);
            result.wordOffsets[result.wordCount] = wordOffset;
        }
        ++result.wordCount;
        result.length = wordOffset + wordLength;
    }

    for (Index wordIndex = result.wordCount; wordIndex < 2; ++wordIndex)
        result.wordOffsets[wordIndex] = result.length;
    return result;
}

/// Do the words `directiveWords` of a language directive select the language and the
/// version that this front end implements? Reports the first word that does not.
///
static bool checkDirectiveWords(
    const ScannedDirectiveWords& directiveWords,
    const TextDiagnosticReporter& reporter)
{
    // This front end implements one language in one version, which the words `slang` and
    // `remastered` name. We report the first place at which the directive departs from
    // those words, and no second one, because a directive that names another language
    // need not name a version of this one.
    //
    const UnownedStringSlice expectedWords[2] = {
        UnownedStringSlice::fromLiteral("slang"),
        UnownedStringSlice::fromLiteral("remastered")};
    for (Index wordIndex = 0; wordIndex < 2; ++wordIndex)
    {
        const UnownedStringSlice word = directiveWords.words[wordIndex];
        if (word == expectedWords[wordIndex])
            continue;

        // A directive that lacks the word is not of the form that the specification
        // requires.
        //
        const Index wordOffset = directiveWords.wordOffsets[wordIndex];
        if (wordIndex >= directiveWords.wordCount)
        {
            reporter.report(Diagnostics::ExpectedTokenInPreprocessorDirective{
                .expectedToken = expectedWords[wordIndex],
                .directive = UnownedStringSlice::fromLiteral("language"),
                .location = reporter.getRange(wordOffset, wordOffset)});
            return false;
        }

        // A directive that names another language or another version is not an error of
        // form, so we add a note that says what this front end implements.
        //
        const SourceRange wordRange = reporter.getRange(wordOffset, wordOffset + word.getLength());
        if (wordIndex == 0)
            reporter.report(Diagnostics::UnknownLanguage{.language = word, .location = wordRange});
        else
            reporter.report(
                Diagnostics::UnknownLanguageVersion{.version = word, .location = wordRange});
        reporter.report(Diagnostics::LanguageImplementedByFrontEnd{.location = wordRange});
        return false;
    }
    return true;
}

/// Is `text`, which follows the second word of a language directive on its line, something
/// that the specification allows there?
///
static bool isAllowedAfterDirectiveWords(UnownedStringSlice text)
{
    // After its two words, the line of a language directive may hold horizontal
    // whitespace and one line comment or documentation line comment, and nothing else. A third word
    // is part of the directive, and it is also something else on the line, so one test covers both:
    // what follows the second word, after horizontal whitespace, has to be the end of the text, the
    // end of the line, or the two slashes that begin a comment of either of those kinds.
    //
    const UnownedStringSlice rest = text.tail(getRunLength(text, isHorizontalSpaceByte));
    if (rest.getLength() == 0)
        return true;
    if (isLineBreakStartByte(rest[0]))
        return true;
    return rest.startsWith(UnownedStringSlice::fromLiteral("//"));
}

ScannedLexeme scanLanguageDirective(
    UnownedStringSlice text,
    SourceLoc textLoc,
    DiagnosticSink* sink)
{
    SLANG_RELEASE_ASSERT(sink);
    SLANG_RELEASE_ASSERT(text.startsWith(UnownedStringSlice::fromLiteral("#language")));
    const TextDiagnosticReporter reporter{textLoc, sink};

    const ScannedDirectiveWords directiveWords = scanDirectiveWords(text);
    ScannedLexeme lexeme{LexemeKind::LanguageDirective, text.head(directiveWords.length)};

    // The directive has two rules, and we check each, so that a directive that breaks
    // both gets an error for each.
    //
    if (!checkDirectiveWords(directiveWords, reporter))
        lexeme.isMalformed = true;

    // The second rule concerns what follows the second word, so it applies only to a
    // directive that has one.
    //
    if (directiveWords.wordCount < 2)
        return lexeme;
    const Index secondWordEndOffset =
        directiveWords.wordOffsets[1] + directiveWords.words[1].getLength();
    const UnownedStringSlice textAfterWords = text.tail(secondWordEndOffset);
    if (isAllowedAfterDirectiveWords(textAfterWords))
        return lexeme;

    const Index unexpectedOffset =
        secondWordEndOffset + getRunLength(textAfterWords, isHorizontalSpaceByte);
    reporter.report(Diagnostics::UnexpectedTokensAfterDirective{
        .directive = UnownedStringSlice::fromLiteral("language"),
        .location = reporter.getRange(unexpectedOffset, unexpectedOffset)});
    lexeme.isMalformed = true;
    return lexeme;
}

//
// ## Characters That Begin No Lexeme
//

/// Scan the invalid token at the start of `text`, which begins with no lexeme of the
/// lexical grammar, and report the character that it holds.
///
/// `text` must not be empty. The function reports nothing for an invalid token that
/// holds bytes that are the encoding of no character.
///
static ScannedLexeme scanInvalidCharacter(
    UnownedStringSlice text,
    const TextDiagnosticReporter& reporter)
{
    // The invalid token is one character, and no more, because the character after it
    // can begin a lexeme of the grammar. Bytes that are the encoding of no character make
    // one invalid token as well. The contract of `scanLexeme` leaves the report of such
    // bytes to its caller, because they are an error wherever they stand, and not only
    // where they begin a lexeme.
    //
    const DecodedCharacter character = decodeCharacter(text);
    const UnownedStringSlice spelling = text.head(character.byteCount);
    const ScannedLexeme lexeme{
        .kind = LexemeKind::Invalid,
        .spelling = spelling,
        .isMalformed = true};
    if (!character.isWellFormed)
        return lexeme;

    // A visible ASCII character can stand in the message as it is, and the message gives
    // the scalar value of every other character in hexadecimal.
    //
    if (isVisibleASCIIByte(spelling[0]))
    {
        reporter.report(0, LexerDiagnosticInfos::illegalCharacterPrint, spelling);
        return lexeme;
    }
    reporter.report(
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
    const TextDiagnosticReporter reporter{textLoc, sink};

    // We find the function from the first bytes of `text`. The tests are in the order in
    // which the lexical grammar gives the productions: trivia, identifiers, literals, and
    // then punctuation and operators.
    //
    // The order matters for one pair of tests. A text that begins with `//` or with `/*`
    // begins with a comment, and it also begins with the spelling of the operator `/`.
    // The specification says that such a text begins with the comment, so the tests for
    // comments come before the search for the spelling of a punctuation or an operator.
    //
    const char firstByte = text[0];
    if (isHorizontalSpaceByte(firstByte))
        return scanHorizontalSpace(text);
    if (isLineBreakStartByte(firstByte))
        return scanLineBreak(text);
    if (text.startsWith(UnownedStringSlice::fromLiteral("//")))
        return scanLineOrDocLineComment(text);
    if (text.startsWith(UnownedStringSlice::fromLiteral("/*")))
        return scanBlockOrDocBlockComment(text, reporter);
    if (isIdentifierStartByte(firstByte))
        return scanIdentifierOrUnderscore(text);
    if (isDecimalDigitByte(firstByte))
        return scanNumericLiteral(text, reporter);
    if (firstByte == '"')
        return scanStringLiteral(text, reporter);
    if (firstByte == '\'')
        return scanCharacterLiteral(text, reporter);

    ScannedLexeme punctuationOrOperator;
    if (tryScanPunctuationOrOperator(text, punctuationOrOperator))
        return punctuationOrOperator;

    // When execution reaches this point, `text` begins with no lexeme of the lexical
    // grammar that this function scans. A `#` is the one such character that can be part
    // of something that a programmer meant, so it has a function of its own.
    //
    if (firstByte == '#')
        return scanMisplacedNumberSign(text, reporter);
    return scanInvalidCharacter(text, reporter);
}

} // namespace SlangRemastered
