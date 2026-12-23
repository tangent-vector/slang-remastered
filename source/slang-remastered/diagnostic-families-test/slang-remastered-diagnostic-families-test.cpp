// slang-remastered-diagnostic-families-test.cpp

//
// # Testing That the Two Families of Diagnostic Structs Agree
//
// The build generates two families of diagnostic structs from the definitions in
// `source/slang/slang-diagnostics.lua`, with one struct of each family for each definition:
//
// - The structs of `Slang::Diagnostics`, which `source/slang/slang-rich-diagnostics.h`
//   declares, hold pointers to AST nodes and to IR instructions.
// - The structs of `SlangRemastered::Diagnostics`, which
//   `source/slang-remastered/front-end/slang-remastered-diagnostics.h` declares, hold text
//   and source ranges.
//
// A diagnostic must read the same whichever family reports it. The two families come from
// separate templates, so only a test shows that the templates agree. This file implements
// `slang-remastered-diagnostic-families-test`, an executable that reports a diagnostic
// through its struct of each family, with equal arguments, and compares the two texts that
// a diagnostic sink writes, byte for byte. It also checks that the two structs give the
// sink the same `DiagnosticInfo` object, from which the sink works out the severity with
// which it reports the diagnostic. `slang-remastered.md` says how to build and run the
// executable, and why it links the objects of the remastered library.
//
// The test compares only diagnostics whose struct of `Slang::Diagnostics` holds strings
// and source locations, because the executable creates no AST node and no IR instruction
// for a struct to point to. Between them, the definitions of those diagnostics have each
// element that the templates generate code for, apart from a variadic span or note:
//
// - A message with a line break, and a diagnostic without a span
// - A primary span, and a message with double quotes
// - A secondary span
// - A note
//
// Every definition with a variadic span or note also names an AST node or an IR
// instruction, as a parameter or as a location. The unit tests of the front end check the
// struct of one of those definitions against the text of the definition.
//

#include "compiler-core/slang-diagnostic-sink.h"
#include "compiler-core/slang-lexer.h"
#include "compiler-core/slang-source-loc.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"
#include "slang/slang-rich-diagnostics.h"

#include <stdio.h>

namespace
{

using Slang::DiagnosticSink;
using Slang::Lexer;
using Slang::PathInfo;
using Slang::SourceFile;
using Slang::SourceLoc;
using Slang::SourceManager;
using Slang::SourceRange;
using Slang::SourceView;
using Slang::String;

/// The source code in which the diagnostics of the test have their locations.
///
/// The code does not have to be valid: the test reports its diagnostics itself, and only
/// the sink reads the code, to show the line of each location.
///
const char* const kSourceText = "#if defined(A\n"
                                "#else\n"
                                "#elif B\n"
                                "#endif\n"
                                "int f() }\n";

/// Get the text that a diagnostic sink writes for a diagnostic.
///
/// `diagnostic` is a diagnostic struct of either family, and `sourceManager` holds the
/// source file of its locations.
///
template<typename DiagnosticStruct>
String renderDiagnostic(SourceManager* sourceManager, const DiagnosticStruct& diagnostic)
{
    // A sink without a writer collects what it writes in `outputBuffer`. We give the sink
    // the lexer with which the compiler sizes the underline of a location that has no
    // length, so that the text is the one that a user of the compiler sees.
    //
    DiagnosticSink sink(sourceManager, Lexer::sourceLocationLexer);
    sink.diagnose(diagnostic);
    return sink.outputBuffer.produceString();
}

/// Do the two structs of one diagnostic give a diagnostic sink the same `DiagnosticInfo`
/// object and the same text?
///
/// `compilerStruct` is the struct of `Slang::Diagnostics` and `frontEndStruct` the struct
/// of `SlangRemastered::Diagnostics`, with equal arguments. `diagnosticName` is the name of
/// their diagnostic, with which the function reports the outcome on standard output: one
/// line for a comparison that passed, and the reason, with both texts, for one that failed.
///
/// The comparison also fails when the texts are empty, because two sinks that wrote
/// nothing would otherwise pass for two families that agree.
///
template<typename CompilerStruct, typename FrontEndStruct>
bool doStructsAgree(
    const char* diagnosticName,
    SourceManager* sourceManager,
    const CompilerStruct& compilerStruct,
    const FrontEndStruct& frontEndStruct)
{
    if (CompilerStruct::getInfo() != FrontEndStruct::getInfo())
    {
        printf("%s: FAILED\n", diagnosticName);
        printf("the two structs return different `DiagnosticInfo` objects\n");
        return false;
    }

    String compilerText = renderDiagnostic(sourceManager, compilerStruct);
    String frontEndText = renderDiagnostic(sourceManager, frontEndStruct);
    if (compilerText.getLength() == 0 || compilerText != frontEndText)
    {
        printf("%s: FAILED\n", diagnosticName);
        printf("text through `Slang::Diagnostics`:\n%s\n", compilerText.getBuffer());
        printf("text through `SlangRemastered::Diagnostics`:\n%s\n", frontEndText.getBuffer());
        return false;
    }

    printf("%s: passed\n", diagnosticName);
    return true;
}

} // namespace

/// Compare the two structs of each diagnostic of the test, and write the outcome of each
/// comparison to standard output.
///
/// Returns 0 when every comparison passed, and 1 otherwise.
///
int main()
{
    // The diagnostics need locations in a source file, so that the sink has a line of
    // source code to show for each span. We make the file from `kSourceText`.
    //
    SourceManager sourceManager;
    sourceManager.initialize(nullptr, nullptr);
    String sourceText = kSourceText;
    SourceFile* sourceFile = sourceManager.createSourceFileWithString(
        PathInfo::makeFromString("diagnostic-families-test.slang"),
        sourceText);
    SourceView* sourceView = sourceManager.createSourceView(sourceFile, nullptr, SourceLoc());

    // Each location of the test is where a piece of text first occurs in the source code.
    //
    auto getLocOf = [&](const char* text)
    {
        Slang::Index offset = sourceText.indexOf(text);
        SLANG_RELEASE_ASSERT(offset >= 0);
        return sourceView->getRange().begin + offset;
    };
    SourceLoc openingParenLoc = getLocOf("(");
    SourceLoc endOfFirstLineLoc = getLocOf("\n");
    SourceLoc elseLoc = getLocOf("#else");
    SourceLoc elifLoc = getLocOf("#elif");
    SourceLoc closingBraceLoc = getLocOf("}");

    //
    // A struct of `Slang::Diagnostics` takes each location below as a `SourceLoc`, and
    // makes a range without a length from it. The equal argument for a struct of
    // `SlangRemastered::Diagnostics` is therefore that same range.
    //

    int failedComparisonCount = 0;

    // The definition has a message with a line break, and no span:
    //
    //     standalone_note(
    //         "performance-benchmark-result",
    //         103,
    //         "compiler performance benchmark:\\n~benchmarkOutput"
    //     )
    //
    if (!doStructsAgree(
            "performance-benchmark-result",
            &sourceManager,
            Slang::Diagnostics::PerformanceBenchmarkResult{.benchmarkOutput = "parsing: 2 ms"},
            SlangRemastered::Diagnostics::PerformanceBenchmarkResult{
                .benchmarkOutput = "parsing: 2 ms"}))
    {
        failedComparisonCount++;
    }

    // The definition has a primary span whose message holds double quotes:
    //
    //     err(
    //         "token-name-expected",
    //         20006,
    //         "expected token",
    //         span { loc = "location", message = "\"~tokenName\" expected" }
    //     )
    //
    if (!doStructsAgree(
            "token-name-expected",
            &sourceManager,
            Slang::Diagnostics::TokenNameExpected{.tokenName = "{", .location = closingBraceLoc},
            SlangRemastered::Diagnostics::TokenNameExpected{
                .tokenName = "{",
                .location = SourceRange(closingBraceLoc)}))
    {
        failedComparisonCount++;
    }

    // The definition has a secondary span:
    //
    //     err(
    //         "expected-token-in-preprocessor-expression",
    //         15200,
    //         "preprocessor parse error",
    //         span {
    //             loc = "location",
    //             message = "expected '~expectedToken' in preprocessor expression"
    //         },
    //         span { loc = "openingLoc", message = "opening '~openingToken'" }
    //     )
    //
    if (!doStructsAgree(
            "expected-token-in-preprocessor-expression",
            &sourceManager,
            Slang::Diagnostics::ExpectedTokenInPreprocessorExpression{
                .expectedToken = ")",
                .openingToken = "(",
                .location = endOfFirstLineLoc,
                .openingLoc = openingParenLoc},
            SlangRemastered::Diagnostics::ExpectedTokenInPreprocessorExpression{
                .expectedToken = ")",
                .openingToken = "(",
                .location = SourceRange(endOfFirstLineLoc),
                .openingLoc = SourceRange(openingParenLoc)}))
    {
        failedComparisonCount++;
    }

    // The definition has a note:
    //
    //     err(
    //         "directive-after-else",
    //         15002,
    //         "'~directive' directive after '#else'",
    //         span { loc = "location", message = "'~directive' directive after '#else'" },
    //         note { message = "see '~elseDirective' directive", span { loc = "elseLoc" } }
    //     )
    //
    if (!doStructsAgree(
            "directive-after-else",
            &sourceManager,
            Slang::Diagnostics::DirectiveAfterElse{
                .directive = "#elif",
                .elseDirective = "#else",
                .location = elifLoc,
                .elseLoc = elseLoc},
            SlangRemastered::Diagnostics::DirectiveAfterElse{
                .directive = "#elif",
                .elseDirective = "#else",
                .location = SourceRange(elifLoc),
                .elseLoc = SourceRange(elseLoc)}))
    {
        failedComparisonCount++;
    }

    // The exit code tells the caller of the executable whether a comparison failed.
    //
    if (failedComparisonCount != 0)
        return 1;
    return 0;
}
