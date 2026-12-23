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

// The test `scannerReadsNoLexemeFromOtherText` checks that the scanner reads nothing
// from an empty text, and nothing from a text whose first character begins no lexeme
// of a kind that the schema defines, whatever follows that character.
//
SLANG_UNIT_TEST(scannerReadsNoLexemeFromOtherText, NoRenderApi)
{
    SLANG_CHECK(doesScannerReadNoLexeme(""));
    SLANG_CHECK(doesScannerReadNoLexeme("#"));
    SLANG_CHECK(doesScannerReadNoLexeme("# \n"));
}
