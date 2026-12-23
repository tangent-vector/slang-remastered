// unit-test-scanner.cpp

//
// This file tests the scanner, which `slang-remastered-scanner.h` declares: for a text,
// which lexeme the scanner reads from the start of the text, and for which texts it
// reads none.
//

#include "slang-remastered/front-end/lexer/slang-remastered-scanner.h"
#include "unit-test/slang-unit-test.h"

using Slang::UnownedStringSlice;
using SlangRemastered::LexemeKind;
using SlangRemastered::ScannedLexeme;
using SlangRemastered::tryScanLexeme;

/// Does the scanner read, from the start of `text`, a lexeme of the kind `expectedKind`
/// whose spelling is `expectedSpelling`?
///
static bool doesScannerRead(const char* text, LexemeKind expectedKind, const char* expectedSpelling)
{
    ScannedLexeme lexeme;
    if (!tryScanLexeme(UnownedStringSlice(text), lexeme))
        return false;
    if (lexeme.kind != expectedKind)
        return false;
    return lexeme.spelling == UnownedStringSlice(expectedSpelling);
}

/// Does the scanner read no lexeme from the start of `text`?
///
static bool doesScannerReadNoLexeme(const char* text)
{
    ScannedLexeme lexeme;
    return !tryScanLexeme(UnownedStringSlice(text), lexeme);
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

// The test `scannerReadsNoLexemeFromOtherText` checks that the scanner reads nothing
// from an empty text, and nothing from a text whose first character begins no lexeme
// of a kind that the schema defines, whatever follows that character.
//
SLANG_UNIT_TEST(scannerReadsNoLexemeFromOtherText, NoRenderApi)
{
    SLANG_CHECK(doesScannerReadNoLexeme(""));
    SLANG_CHECK(doesScannerReadNoLexeme("#"));
    SLANG_CHECK(doesScannerReadNoLexeme("# \n"));

    // One slash begins no comment.
    //
    SLANG_CHECK(doesScannerReadNoLexeme("/"));
    SLANG_CHECK(doesScannerReadNoLexeme("/ /"));

    // A digit begins no identifier.
    //
    SLANG_CHECK(doesScannerReadNoLexeme("1a"));
}
