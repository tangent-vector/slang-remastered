// unit-test-fiddle-templates-only.cpp

#include "core/slang-io.h"
#include "core/slang-process-util.h"
#include "generator-path.h"
#include "temporary-directory.h"
#include "unit-test/slang-unit-test.h"

using namespace Slang;

//
// # Tests for the `--templates-only` Option of `slang-fiddle`
//
// `tools/slang-fiddle/README.md` describes the `slang-fiddle` tool and the
// two things that it does with an input file: it scrapes the declarations
// that are marked with the `FIDDLE()` macro, and it evaluates text templates.
// The README also describes the `--templates-only` option, with which the
// tool does not scrape, and reports an error for each appearance of the
// name `FIDDLE` outside of a template marker in an input file. The template
// markers are `FIDDLE TEMPLATE`, `FIDDLE OUTPUT`, and `FIDDLE END`.
//
// Each test of the option runs `slang-fiddle` twice on one input file: once
// without the option, which this file calls an *ordinary run*, and once with
// it. The test then checks the results of the runs.
//
// The last test in this file is about the exit status of an ordinary run
// that reports an error. The error of a run with the option fails a build
// through the same exit status.
//

/// A kind of run of `slang-fiddle` that the tests perform.
///
enum class FiddleRunKind
{
    /// A run without `--templates-only`, which scrapes its input files and
    /// evaluates the text templates in them.
    ///
    Ordinary,

    /// A run with `--templates-only`.
    ///
    TemplatesOnly,
};

/// What one run of `slang-fiddle` on a single input file did.
///
struct FiddleRunResult
{
    /// The exit status of the tool, and the text that it printed.
    ///
    ExecuteResult processResult;

    /// The text of the input file before the run, as `File::readAllText()` returns it.
    ///
    String inputFileTextBeforeRun;

    /// The text of the input file after the run, as `File::readAllText()` returns it.
    ///
    /// This text equals `inputFileTextBeforeRun` unless the run changed the
    /// input file.
    ///
    String inputFileTextAfterRun;

    /// Whether the run wrote an output file for the input file.
    ///
    bool didWriteOutputFile = false;

    /// The text of the output file.
    ///
    /// This string is empty when the run wrote no output file.
    ///
    String outputFileText;
};

/// Run `slang-fiddle` on a single input file, and collect what the run did.
///
/// This function creates the directory `runDirectory`, writes `inputFileText`
/// to a file named `inputFileName` under that directory, and runs the tool at
/// `fiddlePath` on the file. It passes `--templates-only` to the tool when
/// `runKind` is `FiddleRunKind::TemplatesOnly`.
///
/// `runDirectory` must not exist yet.
///
/// Aborts the current test when `runDirectory` exists, when it cannot create
/// or read the files, and when it cannot start the tool.
///
static FiddleRunResult runFiddleOnInputFile(
    const String& fiddlePath,
    FiddleRunKind runKind,
    const String& runDirectory,
    const char* inputFileName,
    const char* inputFileText)
{
    FiddleRunResult result;

    // A directory that already exists could hold an output file from an
    // earlier run, which we would then take for an output file of this one.
    //
    SLANG_CHECK_ABORT(!File::exists(runDirectory));

    // The tool forms the path of an input file by putting one prefix directly
    // before the name of the file, and the path of the matching output file
    // by putting another prefix directly before that name and `.fiddle`
    // after it. Each of our prefixes is a directory under `runDirectory`,
    // followed by the `/` that separates the directory from the name.
    //
    const String inputDirectory = Path::combine(runDirectory, "in");
    const String outputDirectory = Path::combine(runDirectory, "out");
    SLANG_CHECK_ABORT(Path::createDirectoryRecursive(inputDirectory));
    SLANG_CHECK_ABORT(Path::createDirectoryRecursive(outputDirectory));

    const String inputPathPrefix = inputDirectory + "/";
    const String outputPathPrefix = outputDirectory + "/";
    const String inputFilePath = inputPathPrefix + inputFileName;
    const String outputFilePath = outputPathPrefix + inputFileName + ".fiddle";

    // What `File::readAllText()` returns for a file is not always the text
    // that `File::writeAllText()` was given for it: both functions convert
    // line endings, and `File::writeAllText()` drops a line feed at the
    // very start of a text. We therefore read the input file back before
    // the run. A test can then compare two texts that `File::readAllText()`
    // returned, which differ only if the run changed the file.
    //
    SLANG_CHECK_ABORT(SLANG_SUCCEEDED(File::writeAllText(inputFilePath, inputFileText)));
    SLANG_CHECK_ABORT(
        SLANG_SUCCEEDED(File::readAllText(inputFilePath, result.inputFileTextBeforeRun)));

    CommandLine commandLine;
    commandLine.setExecutableLocation(
        ExecutableLocation(ExecutableLocation::Type::Path, fiddlePath));
    if (runKind == FiddleRunKind::TemplatesOnly)
        commandLine.addArg("--templates-only");
    commandLine.addArg("-i");
    commandLine.addArg(inputPathPrefix);
    commandLine.addArg("-o");
    commandLine.addArg(outputPathPrefix);
    commandLine.addArg(inputFileName);
    SLANG_CHECK_ABORT(SLANG_SUCCEEDED(ProcessUtil::execute(commandLine, result.processResult)));

    SLANG_CHECK_ABORT(
        SLANG_SUCCEEDED(File::readAllText(inputFilePath, result.inputFileTextAfterRun)));

    // The output directory was empty before the run, so an output file
    // that exists now is one that the run wrote.
    //
    result.didWriteOutputFile = File::exists(outputFilePath);
    if (result.didWriteOutputFile)
    {
        SLANG_CHECK_ABORT(
            SLANG_SUCCEEDED(File::readAllText(outputFilePath, result.outputFileText)));
    }

    return result;
}

/// The results of an ordinary run of `slang-fiddle` and of a run with `--templates-only`, on the
/// same input.
///
struct FiddleRunResultPair
{
    /// The result of the run without `--templates-only`.
    ///
    FiddleRunResult ordinaryRunResult;

    /// The result of the run with `--templates-only`.
    ///
    FiddleRunResult templatesOnlyRunResult;
};

/// Run `slang-fiddle` on a single input file twice, without `--templates-only` and with it.
///
/// Each run gets its own copy of the input file, in a temporary directory
/// that this function deletes before it returns.
///
/// Marks the current test as ignored, and aborts it, when
/// `SlangUnitTest::getGeneratorPathOrIgnoreTest()` does not find the tool.
/// Aborts the current test when a run cannot be carried out.
///
static FiddleRunResultPair runFiddleOnInputFileWithoutAndWithTemplatesOnly(
    UnitTestContext* context,
    const char* inputFileName,
    const char* inputFileText)
{
    const String fiddlePath = SlangUnitTest::getGeneratorPathOrIgnoreTest(context, "slang-fiddle");

    // The tool overwrites its input file, so the two runs must not share one.
    // We give each run a directory of its own to hold its files.
    //
    SlangUnitTest::TemporaryDirectory testDirectory("fiddle-test");

    FiddleRunResultPair results;
    results.ordinaryRunResult = runFiddleOnInputFile(
        fiddlePath,
        FiddleRunKind::Ordinary,
        Path::combine(testDirectory.getPath(), "ordinary"),
        inputFileName,
        inputFileText);
    results.templatesOnlyRunResult = runFiddleOnInputFile(
        fiddlePath,
        FiddleRunKind::TemplatesOnly,
        Path::combine(testDirectory.getPath(), "templates-only"),
        inputFileName,
        inputFileText);
    return results;
}

/// The text of an input file that takes all of its generated code from text templates.
///
/// Between them, the two templates use each construct of a template: a line
/// of Lua statements, a splice of an identifier, and a splice of an
/// expression.
///
/// The text holds the characters `FIDDLE` only where a run with
/// `--templates-only` accepts them: in the three template markers, at the
/// end of the longer identifier `DESCRIBE_FIDDLE`, and at the start of the
/// longer identifiers `FIDDLE_HELPER` and `FIDDLE_GENERATED_OUTPUT_ID`.
///
/// The two lines after the first `FIDDLE OUTPUT` marker stand for what an
/// earlier run of the tool left in the file. They differ from what a run on
/// this file writes there, so that a test can see that a run replaced them.
///
static const char kInputFileTextWithOnlyTemplates[] = R"(// shapes.h
#pragma once

#define DESCRIBE_FIDDLE(x) #x
#define FIDDLE_HELPER(x) x

#if 0 // FIDDLE TEMPLATE:
%local shapes = { "Circle", "Square" }
%for _, shape in ipairs(shapes) do
struct $shape;
%end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 7
#include "an-earlier-name-of-shapes.h.fiddle"
#endif // FIDDLE END

#if 0 // FIDDLE TEMPLATE:
static const int kSideCountOfSquare = $(2 + 2);
#else // FIDDLE OUTPUT:
#endif // FIDDLE END
)";

/// The text of an input file that has a declaration marked for scraping, and a text template.
///
/// The name `FIDDLE` appears outside of a template marker three times:
/// without parentheses in the comment on line 6, where the scraper does not
/// see it, and in the two invocations of the macro on lines 7 and 10.
///
/// The line after the `FIDDLE OUTPUT` marker differs from what a run on this
/// file writes there, so that a run which gets as far as overwriting its
/// input file changes the file.
///
static const char kInputFileTextWithFiddleInvocations[] = R"(// node.h
#pragma once

#include "node.h.fiddle"

// The FIDDLE macro marks the declaration below for scraping.
FIDDLE()
struct Node
{
    FIDDLE(...)
};

#if 0 // FIDDLE TEMPLATE:
struct NodeVisitor;
#else // FIDDLE OUTPUT:
// A run that overwrites this file replaces this line.
#endif // FIDDLE END
)";

/// The text of an input file in which the scraper does not find an invocation of `FIDDLE()`.
///
/// The Lua string on line 3 holds `/*`. The lexer, through which the scraper
/// reads a file, takes those two characters for the start of a block comment
/// that nothing ends, so the scraper sees no token after them.
///
/// After line 3, the name `FIDDLE` appears outside of a template marker
/// three times: in the body of the template on line 4, on line 7, where a
/// line break separates the name from the parentheses of the invocation, and
/// on line 10, where the name is the last word of the text.
///
static const char kInputFileTextThatLexerMisreads[] = R"(// probe.h
#if 0 // FIDDLE TEMPLATE:
%local commentStart = [[ /* ]]
// This line of the body mentions FIDDLE.
#else // FIDDLE OUTPUT:
#endif // FIDDLE END
FIDDLE
()
struct Probe {};
// The last word of this text is FIDDLE)";

/// The text of an input file that an ordinary run rejects.
///
/// The file invokes `FIDDLE()` on line 3, and does not include the output
/// file of the tool, as a file that invokes the macro has to.
///
static const char kInputFileTextWithoutIncludeOfOutputFile[] = R"(// orphan.h
#pragma once
FIDDLE()
struct Orphan
{
    FIDDLE(...)
};
)";

SLANG_UNIT_TEST(fiddleTemplatesOnlyEvaluatesTemplatesAsOrdinaryRunDoes, NoRenderApi)
{
    const FiddleRunResultPair results = runFiddleOnInputFileWithoutAndWithTemplatesOnly(
        unitTestContext,
        "shapes.h",
        kInputFileTextWithOnlyTemplates);
    const FiddleRunResult& ordinaryRunResult = results.ordinaryRunResult;
    const FiddleRunResult& templatesOnlyRunResult = results.templatesOnlyRunResult;

    // The ordinary run has to succeed and to evaluate both templates, or
    // else the comparison that follows would hold for two runs that did
    // nothing.
    //
    SLANG_CHECK(ordinaryRunResult.processResult.resultCode == 0);
    SLANG_CHECK(ordinaryRunResult.didWriteOutputFile);
    SLANG_CHECK(ordinaryRunResult.outputFileText.contains("struct Circle;"));
    SLANG_CHECK(ordinaryRunResult.outputFileText.contains("struct Square;"));
    SLANG_CHECK(ordinaryRunResult.outputFileText.contains("kSideCountOfSquare = 4;"));
    SLANG_CHECK(ordinaryRunResult.inputFileTextAfterRun.contains("#include \"shapes.h.fiddle\""));
    SLANG_CHECK(!ordinaryRunResult.inputFileTextAfterRun.contains("an-earlier-name-of-shapes"));

    // The option must not change what the tool makes of a text template:
    // the run with the option succeeds, writes the same output file, and
    // rewrites the input file in the same way. That the run succeeds also
    // shows that it does not diagnose the name `FIDDLE` in a template
    // marker, or the characters `FIDDLE` in a longer identifier.
    //
    SLANG_CHECK(templatesOnlyRunResult.processResult.resultCode == 0);
    SLANG_CHECK(templatesOnlyRunResult.didWriteOutputFile);
    SLANG_CHECK(templatesOnlyRunResult.outputFileText == ordinaryRunResult.outputFileText);
    SLANG_CHECK(
        templatesOnlyRunResult.inputFileTextAfterRun == ordinaryRunResult.inputFileTextAfterRun);
}

SLANG_UNIT_TEST(fiddleTemplatesOnlyDiagnosesFiddleMacroNameOutsideTemplateMarker, NoRenderApi)
{
    const FiddleRunResultPair results = runFiddleOnInputFileWithoutAndWithTemplatesOnly(
        unitTestContext,
        "node.h",
        kInputFileTextWithFiddleInvocations);
    const FiddleRunResult& ordinaryRunResult = results.ordinaryRunResult;
    const FiddleRunResult& templatesOnlyRunResult = results.templatesOnlyRunResult;

    // The ordinary run accepts the file, scrapes it, and overwrites it.
    // That shows that the errors of the other run come from the option and
    // not from a mistake in the file, and that a run which completes does
    // change this file.
    //
    SLANG_CHECK(ordinaryRunResult.processResult.resultCode == 0);
    SLANG_CHECK(ordinaryRunResult.didWriteOutputFile);
    SLANG_CHECK(ordinaryRunResult.outputFileText.contains("BEGIN FIDDLE SCRAPER OUTPUT"));
    SLANG_CHECK(
        ordinaryRunResult.inputFileTextAfterRun != ordinaryRunResult.inputFileTextBeforeRun);

    // The run with the option fails. For each appearance of the name
    // outside of a template marker, it prints error 700001
    // (`fiddleMacroNameOutsideTemplateMarker`) with the file and the line.
    // The text of that error names the option.
    //
    const String& diagnostics = templatesOnlyRunResult.processResult.standardError;
    SLANG_CHECK(templatesOnlyRunResult.processResult.resultCode != 0);
    SLANG_CHECK(diagnostics.contains("node.h(6): error 700001"));
    SLANG_CHECK(diagnostics.contains("node.h(7): error 700001"));
    SLANG_CHECK(diagnostics.contains("node.h(10): error 700001"));
    SLANG_CHECK(diagnostics.contains("--templates-only"));

    // A run that fails in this way writes no output file, and leaves the
    // input file as it was.
    //
    SLANG_CHECK(!templatesOnlyRunResult.didWriteOutputFile);
    SLANG_CHECK(
        templatesOnlyRunResult.inputFileTextAfterRun ==
        templatesOnlyRunResult.inputFileTextBeforeRun);
}

SLANG_UNIT_TEST(fiddleTemplatesOnlyDiagnosesFiddleMacroNameThatScraperDoesNotFind, NoRenderApi)
{
    const FiddleRunResultPair results = runFiddleOnInputFileWithoutAndWithTemplatesOnly(
        unitTestContext,
        "probe.h",
        kInputFileTextThatLexerMisreads);
    const FiddleRunResult& ordinaryRunResult = results.ordinaryRunResult;
    const FiddleRunResult& templatesOnlyRunResult = results.templatesOnlyRunResult;

    // The ordinary run succeeds, and writes no scraper output for the
    // invocation of `FIDDLE()` on line 7, because the scraper did not find
    // it. A search for the name among the tokens of the lexer would miss it
    // in the same way, which is why a run with the option searches the text
    // of the file.
    //
    SLANG_CHECK(ordinaryRunResult.processResult.resultCode == 0);
    SLANG_CHECK(ordinaryRunResult.didWriteOutputFile);
    SLANG_CHECK(!ordinaryRunResult.outputFileText.contains("BEGIN FIDDLE SCRAPER OUTPUT"));

    // The run with the option prints error 700001
    // (`fiddleMacroNameOutsideTemplateMarker`) for the name in the body of
    // the template, for the name before a line break, and for the name at
    // the end of the text.
    //
    const String& diagnostics = templatesOnlyRunResult.processResult.standardError;
    SLANG_CHECK(templatesOnlyRunResult.processResult.resultCode != 0);
    SLANG_CHECK(diagnostics.contains("probe.h(4): error 700001"));
    SLANG_CHECK(diagnostics.contains("probe.h(7): error 700001"));
    SLANG_CHECK(diagnostics.contains("probe.h(10): error 700001"));
}

SLANG_UNIT_TEST(fiddleExitsWithFailureWhenOrdinaryRunReportsError, NoRenderApi)
{
    const String fiddlePath =
        SlangUnitTest::getGeneratorPathOrIgnoreTest(unitTestContext, "slang-fiddle");
    SlangUnitTest::TemporaryDirectory testDirectory("fiddle-test");
    const FiddleRunResult ordinaryRunResult = runFiddleOnInputFile(
        fiddlePath,
        FiddleRunKind::Ordinary,
        Path::combine(testDirectory.getPath(), "ordinary"),
        "orphan.h",
        kInputFileTextWithoutIncludeOfOutputFile);

    // The tool exits with a failure status whenever it reports an error.
    // The ordinary run reports error 502001 (`expectedIncludeOfOutputHeader`)
    // for this file, and writes no output file.
    //
    SLANG_CHECK(ordinaryRunResult.processResult.standardError.contains("error 502001"));
    SLANG_CHECK(ordinaryRunResult.processResult.resultCode != 0);
    SLANG_CHECK(!ordinaryRunResult.didWriteOutputFile);
}
