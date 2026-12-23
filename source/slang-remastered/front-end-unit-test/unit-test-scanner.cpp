// unit-test-scanner.cpp

//
// This file tests the scanner, which `slang-remastered-scanner.h` declares: for a text,
// which lexeme the scanner reads from the start of the text, and what it reports.
//

#include "slang-remastered-test-source-text.h"
#include "slang-remastered/front-end/lexer/slang-remastered-scanner.h"
#include "unit-test/slang-unit-test.h"

using Slang::Index;
using Slang::List;
using Slang::String;
using Slang::toSlice;
using Slang::UnownedStringSlice;
using SlangRemastered::kScannerErrorLimit;
using SlangRemastered::LexemeKind;
using SlangRemastered::ScannedLexeme;
using SlangRemastered::scanLexeme;
using SlangRemasteredTest::ReportedDiagnostic;
using SlangRemasteredTest::TestSourceText;
namespace LexemeClasses = SlangRemastered::LexemeClasses;

/// The ID of the diagnostic that the scanner reports for a character that begins no
/// lexeme.
///
static const int kIllegalCharacterID = 10000;

/// The ID of the diagnostic that the scanner reports for bytes that are not the UTF-8
/// encoding of a character.
///
static const int kInvalidUTF8ID = 10006;

/// Does the scanner read, from the start of `text`, a lexeme of the kind `expectedKind`
/// whose spelling is `expectedSpelling`, and report nothing?
///
static bool doesScannerRead(const char* text, LexemeKind expectedKind, const char* expectedSpelling)
{
    TestSourceText source{UnownedStringSlice(text)};
    const ScannedLexeme lexeme = scanLexeme(source.getText(), source.getLoc(0), source.getSink());
    if (lexeme.kind != expectedKind)
        return false;
    if (lexeme.spelling != UnownedStringSlice(expectedSpelling))
        return false;
    return source.getReportedDiagnostics().getCount() == 0;
}

/// Does the scanner read, from the start of `text`, an invalid lexeme whose spelling is
/// `expectedSpelling`, and report exactly one diagnostic, which has the ID `expectedID`
/// and the message `expectedMessage`?
///
static bool doesScannerReadInvalid(
    const char* text,
    const char* expectedSpelling,
    int expectedID,
    const char* expectedMessage)
{
    TestSourceText source{UnownedStringSlice(text)};
    const ScannedLexeme lexeme = scanLexeme(source.getText(), source.getLoc(0), source.getSink());
    if (lexeme.kind != LexemeKind::Invalid)
        return false;
    if (lexeme.spelling != UnownedStringSlice(expectedSpelling))
        return false;

    const List<ReportedDiagnostic> diagnostics = source.getReportedDiagnostics();
    if (diagnostics.getCount() != 1)
        return false;
    if (diagnostics[0].id != expectedID)
        return false;
    return diagnostics[0].message == expectedMessage;
}

/// Does the scanner divide the whole of `text` into lexemes?
///
/// The scanner does so when each lexeme that it reads begins where the lexeme before it
/// ends, holds at least one byte, and ends inside `text`. The spellings of the lexemes,
/// in order, are then `text`.
///
static bool doesScannerDivideWholeText(UnownedStringSlice text)
{
    TestSourceText source(text);
    const UnownedStringSlice sourceText = source.getText();

    Index offset = 0;
    while (offset < sourceText.getLength())
    {
        const UnownedStringSlice rest = sourceText.tail(offset);
        const ScannedLexeme lexeme = scanLexeme(rest, source.getLoc(offset), source.getSink());
        if (lexeme.spelling.begin() != rest.begin())
            return false;

        const Index length = lexeme.spelling.getLength();
        if (length == 0)
            return false;
        if (length > rest.getLength())
            return false;
        offset += length;
    }
    return true;
}

/// Does the scanner read the whole of `text` as one lexeme of the kind `expectedKind`,
/// and is that kind a kind of punctuation?
///
static bool doesScannerReadPunctuation(const char* text, LexemeKind expectedKind)
{
    if (!doesScannerRead(text, expectedKind, text))
        return false;
    return LexemeClasses::kPunctuation.contains(expectedKind);
}

/// Does the scanner read the whole of `text` as one lexeme of the kind `expectedKind`,
/// and is that kind a kind of operator?
///
static bool doesScannerReadOperator(const char* text, LexemeKind expectedKind)
{
    if (!doesScannerRead(text, expectedKind, text))
        return false;
    return LexemeClasses::kOperator.contains(expectedKind);
}

// The test `scannerReadsHorizontalSpace` checks that horizontal space is one lexeme for
// each run of spaces and horizontal tabs, which ends before the first other character
// or at the end of the text.
//
SLANG_UNIT_TEST(scannerReadsHorizontalSpace, NoRenderApi)
{
    SLANG_CHECK(doesScannerRead(" ", LexemeKind::HorizontalSpace, " "));
    SLANG_CHECK(doesScannerRead("\t", LexemeKind::HorizontalSpace, "\t"));
    SLANG_CHECK(doesScannerRead(" \t\t  \t", LexemeKind::HorizontalSpace, " \t\t  \t"));

    SLANG_CHECK(doesScannerRead("  x  ", LexemeKind::HorizontalSpace, "  "));
    SLANG_CHECK(doesScannerRead("\t \n ", LexemeKind::HorizontalSpace, "\t "));
}

// The test `scannerReadsLineBreaks` checks the three forms of a line break, and that
// the scanner reads no other sequence of line feeds and carriage returns as one line
// break.
//
SLANG_UNIT_TEST(scannerReadsLineBreaks, NoRenderApi)
{
    SLANG_CHECK(doesScannerRead("\n", LexemeKind::LineBreak, "\n"));
    SLANG_CHECK(doesScannerRead("\r", LexemeKind::LineBreak, "\r"));
    SLANG_CHECK(doesScannerRead("\r\n", LexemeKind::LineBreak, "\r\n"));

    // A line feed with a carriage return after it is two line breaks, and so are two
    // line feeds and two carriage returns.
    //
    SLANG_CHECK(doesScannerRead("\n\r", LexemeKind::LineBreak, "\n"));
    SLANG_CHECK(doesScannerRead("\n\n", LexemeKind::LineBreak, "\n"));
    SLANG_CHECK(doesScannerRead("\r\r\n", LexemeKind::LineBreak, "\r"));

    // A line break ends before the character that follows it.
    //
    SLANG_CHECK(doesScannerRead("\n ", LexemeKind::LineBreak, "\n"));
    SLANG_CHECK(doesScannerRead("\r\nx", LexemeKind::LineBreak, "\r\n"));
}

// The test `scannerReadsLineComments` checks that a comment that begins with two
// slashes runs to the end of its line, without the line break, or to the end of the
// text, and that its kind follows from the number of slashes that it begins with.
//
SLANG_UNIT_TEST(scannerReadsLineComments, NoRenderApi)
{
    // A comment ends before its line break, whichever form the line break has, and at
    // the end of the text.
    //
    SLANG_CHECK(doesScannerRead("// text", LexemeKind::LineComment, "// text"));
    SLANG_CHECK(doesScannerRead("// text\nnext", LexemeKind::LineComment, "// text"));
    SLANG_CHECK(doesScannerRead("// text\r\nnext", LexemeKind::LineComment, "// text"));
    SLANG_CHECK(doesScannerRead("// text\rnext", LexemeKind::LineComment, "// text"));
    SLANG_CHECK(doesScannerRead("//", LexemeKind::LineComment, "//"));
    SLANG_CHECK(doesScannerRead("//\n", LexemeKind::LineComment, "//"));

    // A comment holds every character of its line, including a character outside ASCII,
    // which is two bytes of the text here.
    //
    SLANG_CHECK(
        doesScannerRead("// caf\xC3\xA9 /* */\n", LexemeKind::LineComment, "// caf\xC3\xA9 /* */"));

    // Exactly three slashes begin a documentation line comment.
    //
    SLANG_CHECK(doesScannerRead("/// text\n", LexemeKind::DocLineComment, "/// text"));
    SLANG_CHECK(doesScannerRead("///", LexemeKind::DocLineComment, "///"));
    SLANG_CHECK(doesScannerRead("///text", LexemeKind::DocLineComment, "///text"));

    // Four or more slashes begin a line comment, and so do two slashes with further
    // slashes later in the comment.
    //
    SLANG_CHECK(doesScannerRead("//// text", LexemeKind::LineComment, "//// text"));
    SLANG_CHECK(doesScannerRead("//////////\n", LexemeKind::LineComment, "//////////"));
    SLANG_CHECK(doesScannerRead("// /// text", LexemeKind::LineComment, "// /// text"));
}

// The test `scannerReadsIdentifiers` checks that an identifier is the whole run of
// letters, digits and underscores at the start of a text, which ends before the first
// other character or at the end of the text.
//
SLANG_UNIT_TEST(scannerReadsIdentifiers, NoRenderApi)
{
    SLANG_CHECK(doesScannerRead("a", LexemeKind::Identifier, "a"));
    SLANG_CHECK(doesScannerRead("a1", LexemeKind::Identifier, "a1"));
    SLANG_CHECK(doesScannerRead("Zz_09", LexemeKind::Identifier, "Zz_09"));

    // An identifier ends before the first character that cannot continue it. A byte of
    // a character outside ASCII is such a character.
    //
    SLANG_CHECK(doesScannerRead("abc def", LexemeKind::Identifier, "abc"));
    SLANG_CHECK(doesScannerRead("abc\n", LexemeKind::Identifier, "abc"));
    SLANG_CHECK(doesScannerRead("abc//", LexemeKind::Identifier, "abc"));
    SLANG_CHECK(doesScannerRead("caf\xC3\xA9", LexemeKind::Identifier, "caf"));

    // An underscore can begin an identifier and can continue one.
    //
    SLANG_CHECK(doesScannerRead("_a", LexemeKind::Identifier, "_a"));
    SLANG_CHECK(doesScannerRead("_1", LexemeKind::Identifier, "_1"));
    SLANG_CHECK(doesScannerRead("__", LexemeKind::Identifier, "__"));
    SLANG_CHECK(doesScannerRead("a_", LexemeKind::Identifier, "a_"));
}

// The test `scannerReadsUnderscore` checks that a single underscore that no letter,
// digit or underscore follows is an underscore and not an identifier.
//
SLANG_UNIT_TEST(scannerReadsUnderscore, NoRenderApi)
{
    SLANG_CHECK(doesScannerRead("_", LexemeKind::Underscore, "_"));
    SLANG_CHECK(doesScannerRead("_ ", LexemeKind::Underscore, "_"));
    SLANG_CHECK(doesScannerRead("_\n", LexemeKind::Underscore, "_"));
    SLANG_CHECK(doesScannerRead("_ _", LexemeKind::Underscore, "_"));
    SLANG_CHECK(doesScannerRead("_#", LexemeKind::Underscore, "_"));
}

// The test `scannerReadsPunctuation` checks every spelling that the production
// `Punctuation` of the lexical grammar lists, apart from the underscore, which
// `scannerReadsUnderscore` checks.
//
SLANG_UNIT_TEST(scannerReadsPunctuation, NoRenderApi)
{
    SLANG_CHECK(doesScannerReadPunctuation("(", LexemeKind::OpenParenthesis));
    SLANG_CHECK(doesScannerReadPunctuation(")", LexemeKind::CloseParenthesis));
    SLANG_CHECK(doesScannerReadPunctuation("[", LexemeKind::OpenSquareBracket));
    SLANG_CHECK(doesScannerReadPunctuation("]", LexemeKind::CloseSquareBracket));
    SLANG_CHECK(doesScannerReadPunctuation("{", LexemeKind::OpenCurlyBrace));
    SLANG_CHECK(doesScannerReadPunctuation("}", LexemeKind::CloseCurlyBrace));
    SLANG_CHECK(doesScannerReadPunctuation(";", LexemeKind::Semicolon));
    SLANG_CHECK(doesScannerReadPunctuation(":", LexemeKind::Colon));
    SLANG_CHECK(doesScannerReadPunctuation(",", LexemeKind::Comma));
    SLANG_CHECK(doesScannerReadPunctuation(".", LexemeKind::Dot));
    SLANG_CHECK(doesScannerReadPunctuation("->", LexemeKind::Arrow));
    SLANG_CHECK(doesScannerReadPunctuation("=>", LexemeKind::DoubleArrow));
    SLANG_CHECK(doesScannerReadPunctuation("@", LexemeKind::At));
    SLANG_CHECK(doesScannerReadPunctuation("=", LexemeKind::Equals));
    SLANG_CHECK(doesScannerReadPunctuation("?", LexemeKind::QuestionMark));
    SLANG_CHECK(doesScannerReadPunctuation("$", LexemeKind::Dollar));
    SLANG_CHECK(doesScannerReadPunctuation("$$", LexemeKind::DollarDollar));
}

// The test `scannerReadsOperators` checks every spelling that the production `Operator`
// of the lexical grammar lists.
//
SLANG_UNIT_TEST(scannerReadsOperators, NoRenderApi)
{
    SLANG_CHECK(doesScannerReadOperator("+", LexemeKind::Plus));
    SLANG_CHECK(doesScannerReadOperator("-", LexemeKind::Minus));
    SLANG_CHECK(doesScannerReadOperator("*", LexemeKind::Asterisk));
    SLANG_CHECK(doesScannerReadOperator("/", LexemeKind::Slash));
    SLANG_CHECK(doesScannerReadOperator("%", LexemeKind::Percent));
    SLANG_CHECK(doesScannerReadOperator("!", LexemeKind::ExclamationMark));
    SLANG_CHECK(doesScannerReadOperator("~", LexemeKind::Tilde));
    SLANG_CHECK(doesScannerReadOperator("&", LexemeKind::Ampersand));
    SLANG_CHECK(doesScannerReadOperator("|", LexemeKind::Pipe));
    SLANG_CHECK(doesScannerReadOperator("^", LexemeKind::Caret));
    SLANG_CHECK(doesScannerReadOperator("<", LexemeKind::LessThan));
    SLANG_CHECK(doesScannerReadOperator(">", LexemeKind::GreaterThan));
    SLANG_CHECK(doesScannerReadOperator("<=", LexemeKind::LessThanEquals));
    SLANG_CHECK(doesScannerReadOperator(">=", LexemeKind::GreaterThanEquals));
    SLANG_CHECK(doesScannerReadOperator("==", LexemeKind::EqualsEquals));
    SLANG_CHECK(doesScannerReadOperator("!=", LexemeKind::ExclamationMarkEquals));
    SLANG_CHECK(doesScannerReadOperator("&&", LexemeKind::AmpersandAmpersand));
    SLANG_CHECK(doesScannerReadOperator("||", LexemeKind::PipePipe));
    SLANG_CHECK(doesScannerReadOperator("<<", LexemeKind::LessThanLessThan));
    SLANG_CHECK(doesScannerReadOperator(">>", LexemeKind::GreaterThanGreaterThan));
    SLANG_CHECK(doesScannerReadOperator("++", LexemeKind::PlusPlus));
    SLANG_CHECK(doesScannerReadOperator("--", LexemeKind::MinusMinus));
    SLANG_CHECK(doesScannerReadOperator("+=", LexemeKind::PlusEquals));
    SLANG_CHECK(doesScannerReadOperator("-=", LexemeKind::MinusEquals));
    SLANG_CHECK(doesScannerReadOperator("*=", LexemeKind::AsteriskEquals));
    SLANG_CHECK(doesScannerReadOperator("/=", LexemeKind::SlashEquals));
    SLANG_CHECK(doesScannerReadOperator("%=", LexemeKind::PercentEquals));
    SLANG_CHECK(doesScannerReadOperator("&=", LexemeKind::AmpersandEquals));
    SLANG_CHECK(doesScannerReadOperator("|=", LexemeKind::PipeEquals));
    SLANG_CHECK(doesScannerReadOperator("^=", LexemeKind::CaretEquals));
    SLANG_CHECK(doesScannerReadOperator("<<=", LexemeKind::LessThanLessThanEquals));
    SLANG_CHECK(doesScannerReadOperator(">>=", LexemeKind::GreaterThanGreaterThanEquals));
}

// The test `scannerReadsLongestPunctuationOrOperator` checks that, where a text begins
// with several spellings of punctuation and operators, the scanner reads the longest of
// them, whatever the rest of the text could be read as.
//
SLANG_UNIT_TEST(scannerReadsLongestPunctuationOrOperator, NoRenderApi)
{
    // A spelling of three characters wins over the spellings of two and of one that it
    // begins with.
    //
    SLANG_CHECK(doesScannerRead("<<=1", LexemeKind::LessThanLessThanEquals, "<<="));
    SLANG_CHECK(doesScannerRead(">>=1", LexemeKind::GreaterThanGreaterThanEquals, ">>="));

    // The scanner reads the longest spelling even where a shorter one would leave a
    // longer spelling for the next lexeme.
    //
    SLANG_CHECK(doesScannerRead("-->", LexemeKind::MinusMinus, "--"));
    SLANG_CHECK(doesScannerRead("==>b", LexemeKind::EqualsEquals, "=="));
    SLANG_CHECK(doesScannerRead(">>>=", LexemeKind::GreaterThanGreaterThan, ">>"));
    SLANG_CHECK(doesScannerRead("+++", LexemeKind::PlusPlus, "++"));
    SLANG_CHECK(doesScannerRead("$$$", LexemeKind::DollarDollar, "$$"));

    // A run of characters that is no spelling of the grammar is read one spelling at a
    // time.
    //
    SLANG_CHECK(doesScannerRead("::", LexemeKind::Colon, ":"));
    SLANG_CHECK(doesScannerRead("...", LexemeKind::Dot, "."));
    SLANG_CHECK(doesScannerRead("<<<", LexemeKind::LessThanLessThan, "<<"));
    SLANG_CHECK(doesScannerRead("=>>", LexemeKind::DoubleArrow, "=>"));
    SLANG_CHECK(doesScannerRead("->>", LexemeKind::Arrow, "->"));
    SLANG_CHECK(doesScannerRead("!==", LexemeKind::ExclamationMarkEquals, "!="));

    // Punctuation and operators end before a character that continues no spelling.
    //
    SLANG_CHECK(doesScannerRead("(a", LexemeKind::OpenParenthesis, "("));
    SLANG_CHECK(doesScannerRead("+ 1", LexemeKind::Plus, "+"));
    SLANG_CHECK(doesScannerRead("=_", LexemeKind::Equals, "="));
}

// The test `scannerReadsSlashesAsCommentOrOperator` checks that two slashes at the start
// of a text begin a comment, and that one slash begins an operator.
//
SLANG_UNIT_TEST(scannerReadsSlashesAsCommentOrOperator, NoRenderApi)
{
    SLANG_CHECK(doesScannerRead("/ /", LexemeKind::Slash, "/"));
    SLANG_CHECK(doesScannerRead("/x//", LexemeKind::Slash, "/"));
    SLANG_CHECK(doesScannerRead("/=/", LexemeKind::SlashEquals, "/="));

    SLANG_CHECK(doesScannerRead("//", LexemeKind::LineComment, "//"));
    SLANG_CHECK(doesScannerRead("//=", LexemeKind::LineComment, "//="));
    SLANG_CHECK(doesScannerRead("///=", LexemeKind::DocLineComment, "///="));
}

// The test `scannerReadsCharacterThatBeginsNoLexemeAsInvalid` checks that a character
// which begins no lexeme of the lexical grammar is one invalid lexeme, and that the
// scanner reports it with a message that shows the character.
//
SLANG_UNIT_TEST(scannerReadsCharacterThatBeginsNoLexemeAsInvalid, NoRenderApi)
{
    // The message shows a printable ASCII character as it is.
    //
    SLANG_CHECK(doesScannerReadInvalid("\\", "\\", kIllegalCharacterID, "illegal character '\\'"));
    SLANG_CHECK(doesScannerReadInvalid("`", "`", kIllegalCharacterID, "illegal character '`'"));
    SLANG_CHECK(doesScannerReadInvalid("#", "#", kIllegalCharacterID, "illegal character '#'"));

    // The invalid lexeme is the one character, whatever follows it. In particular, a
    // backslash does not join a line break that follows it.
    //
    SLANG_CHECK(doesScannerReadInvalid("##", "#", kIllegalCharacterID, "illegal character '#'"));
    SLANG_CHECK(doesScannerReadInvalid("#a", "#", kIllegalCharacterID, "illegal character '#'"));
    SLANG_CHECK(
        doesScannerReadInvalid("\\\n", "\\", kIllegalCharacterID, "illegal character '\\'"));

    // The message shows the scalar value of every other character in hexadecimal.
    //
    SLANG_CHECK(
        doesScannerReadInvalid("\x01", "\x01", kIllegalCharacterID, "illegal character (0x1)"));
    SLANG_CHECK(
        doesScannerReadInvalid("\x7F", "\x7F", kIllegalCharacterID, "illegal character (0x7F)"));

    // A character outside ASCII is one lexeme of all the bytes of its encoding.
    //
    SLANG_CHECK(doesScannerReadInvalid(
        "\xC3\xA9 ",
        "\xC3\xA9",
        kIllegalCharacterID,
        "illegal character (0xE9)"));
    SLANG_CHECK(doesScannerReadInvalid(
        "\xE2\x82\xAC",
        "\xE2\x82\xAC",
        kIllegalCharacterID,
        "illegal character (0x20AC)"));
    SLANG_CHECK(doesScannerReadInvalid(
        "\xF0\x9F\x98\x80",
        "\xF0\x9F\x98\x80",
        kIllegalCharacterID,
        "illegal character (0x1F600)"));
}

// The test `scannerReadsBytesThatEncodeNoCharacterAsInvalid` checks that bytes which are
// not the UTF-8 encoding of a character are one invalid lexeme, and that the scanner
// reports them with a message that shows the bytes. The tests of `decodeCharacter`
// check which bytes encode no character, and how many of them belong together.
//
SLANG_UNIT_TEST(scannerReadsBytesThatEncodeNoCharacterAsInvalid, NoRenderApi)
{
    // A byte that begins no encoding is a lexeme of its own.
    //
    SLANG_CHECK(doesScannerReadInvalid(
        "\x80\x80",
        "\x80",
        kInvalidUTF8ID,
        "invalid UTF-8 byte sequence: 0x80"));

    // An encoding that is cut short is a lexeme of the bytes that are there.
    //
    SLANG_CHECK(doesScannerReadInvalid(
        "\xF0\x9F\x98(",
        "\xF0\x9F\x98",
        kInvalidUTF8ID,
        "invalid UTF-8 byte sequence: 0xF0 0x9F 0x98"));

    // A complete encoding of a surrogate is a lexeme of all its bytes.
    //
    SLANG_CHECK(doesScannerReadInvalid(
        "\xED\xA0\x80 ",
        "\xED\xA0\x80",
        kInvalidUTF8ID,
        "invalid UTF-8 byte sequence: 0xED 0xA0 0x80"));
}

// The test `scannerReportsInvalidLexemeAtItsLocation` checks that the scanner gives a
// diagnostic the source location of the text that it reads, and not the location of the
// start of the source text.
//
SLANG_UNIT_TEST(scannerReportsInvalidLexemeAtItsLocation, NoRenderApi)
{
    // The character `#` is the third character of the second line.
    //
    TestSourceText source(toSlice("ab\n  #"));
    const Index offset = 5;
    scanLexeme(source.getText().tail(offset), source.getLoc(offset), source.getSink());

    const List<ReportedDiagnostic> diagnostics = source.getReportedDiagnostics();
    SLANG_CHECK_ABORT(diagnostics.getCount() == 1);
    SLANG_CHECK(diagnostics[0].line == 2);
    SLANG_CHECK(diagnostics[0].column == 3);
}

// The test `scannerStopsReportingAboveErrorLimit` checks that the scanner reports to a
// sink until the sink holds more errors than the limit, and that it goes on reading
// lexemes after that.
//
SLANG_UNIT_TEST(scannerStopsReportingAboveErrorLimit, NoRenderApi)
{
    const Index characterCount = 2 * kScannerErrorLimit;
    String text;
    text.appendRepeatedChar('#', characterCount);
    TestSourceText source(text.getUnownedSlice());

    Index invalidLexemeCount = 0;
    for (Index offset = 0; offset < characterCount; ++offset)
    {
        const ScannedLexeme lexeme =
            scanLexeme(source.getText().tail(offset), source.getLoc(offset), source.getSink());
        if (lexeme.kind == LexemeKind::Invalid)
            ++invalidLexemeCount;
    }

    // The scanner reports while the sink holds no more errors than the limit, so the
    // last error that it reports is the one that takes the count above the limit.
    //
    SLANG_CHECK(invalidLexemeCount == characterCount);
    SLANG_CHECK(source.getSink()->getErrorCount() == kScannerErrorLimit + 1);
    SLANG_CHECK(source.getReportedDiagnostics().getCount() == kScannerErrorLimit + 1);
}

// The test `scannerDividesEveryTextIntoLexemes` checks, for texts that hold every kind
// of byte, that the scanner reads lexemes up to the end of the text, and that the
// lexemes leave out no byte of the text.
//
SLANG_UNIT_TEST(scannerDividesEveryTextIntoLexemes, NoRenderApi)
{
    SLANG_CHECK(doesScannerDivideWholeText(toSlice("")));
    SLANG_CHECK(doesScannerDivideWholeText(
        toSlice("func f(x : Int) -> Int\r\n{\n\treturn x <<= 1; /// end\n}")));

    // The text holds characters that begin no lexeme, a zero byte among them. It has an
    // odd number of bytes, as `TestSourceText` requires of a text that holds a zero
    // byte.
    //
    SLANG_CHECK(doesScannerDivideWholeText(toSlice("a\0b\\\n`#\"'0\x7F")));

    // The text holds bytes that encode no character, and it ends inside an encoding.
    //
    SLANG_CHECK(doesScannerDivideWholeText(toSlice("\x80\xBF\xC0\xFF\xED\xA0\x80 \xE2\x82")));

    // The text holds every byte value, in ascending order and in descending order. A
    // line feed after the 256 values gives it an odd number of bytes.
    //
    const Index kByteValueCount = 256;
    char ascendingBytes[kByteValueCount + 1];
    char descendingBytes[kByteValueCount + 1];
    for (Index byteValue = 0; byteValue < kByteValueCount; ++byteValue)
    {
        ascendingBytes[byteValue] = char(byteValue);
        descendingBytes[kByteValueCount - 1 - byteValue] = char(byteValue);
    }
    ascendingBytes[kByteValueCount] = '\n';
    descendingBytes[kByteValueCount] = '\n';
    SLANG_CHECK(
        doesScannerDivideWholeText(UnownedStringSlice(ascendingBytes, kByteValueCount + 1)));
    SLANG_CHECK(
        doesScannerDivideWholeText(UnownedStringSlice(descendingBytes, kByteValueCount + 1)));
}
