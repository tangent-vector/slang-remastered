// unit-test-test-source-text.cpp

//
// This file tests `TestSourceText`, which `slang-remastered-test-source-text.h` declares:
// that it holds its text, and that it gives back the diagnostics that its sink receives.
//

#include "compiler-core/slang-core-diagnostics.h"
#include "slang-remastered-test-source-text.h"
#include "unit-test/slang-unit-test.h"

using Slang::List;
using Slang::SourceLoc;
using Slang::toSlice;
using Slang::UnownedStringSlice;
using SlangRemasteredTest::ReportedDiagnostic;
using SlangRemasteredTest::TestSourceText;
namespace LexerDiagnostics = Slang::LexerDiagnostics;

// The test `testSourceTextHoldsItsText` checks that a `TestSourceText` holds every byte
// of the text that it was made from, a zero byte included, and that the source locations
// of the bytes follow one another.
//
SLANG_UNIT_TEST(testSourceTextHoldsItsText, NoRenderApi)
{
    const UnownedStringSlice text = toSlice("a\0b");
    TestSourceText source(text);
    SLANG_CHECK(source.getText() == text);

    const SourceLoc startLoc = source.getLoc(0);
    SLANG_CHECK(startLoc.isValid());
    SLANG_CHECK(source.getLoc(1) == startLoc + 1);
    SLANG_CHECK(source.getLoc(text.getLength()) == startLoc + text.getLength());
}

// The test `testSourceTextReadsReportedDiagnostics` checks that `getReportedDiagnostics`
// gives the diagnostics that the sink has received, in order, each with its ID, its
// message, and the line and the column of the source location that it was reported at.
//
SLANG_UNIT_TEST(testSourceTextReadsReportedDiagnostics, NoRenderApi)
{
    // The character `#` is the third character of the second line.
    //
    TestSourceText source(toSlice("ab\n  #"));
    SLANG_CHECK(source.getReportedDiagnostics().getCount() == 0);

    // We report an error and a warning, so that the test covers a diagnostic that takes
    // an argument and one that takes none.
    //
    source.getSink()->diagnose(source.getLoc(5), LexerDiagnostics::illegalCharacterPrint, "#");
    source.getSink()->diagnose(source.getLoc(1), LexerDiagnostics::octalLiteral);

    const List<ReportedDiagnostic> diagnostics = source.getReportedDiagnostics();
    SLANG_CHECK_ABORT(diagnostics.getCount() == 2);

    SLANG_CHECK(diagnostics[0].id == 10000);
    SLANG_CHECK(diagnostics[0].line == 2);
    SLANG_CHECK(diagnostics[0].column == 3);
    SLANG_CHECK(diagnostics[0].message == "illegal character '#'");

    SLANG_CHECK(diagnostics[1].id == 10002);
    SLANG_CHECK(diagnostics[1].line == 1);
    SLANG_CHECK(diagnostics[1].column == 2);
    SLANG_CHECK(diagnostics[1].message == "'0' prefix indicates octal literal");
}
