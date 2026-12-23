// unit-test-diagnostics.cpp

//
// This file tests the diagnostic structs that `slang-remastered-diagnostics.h` declares.
//
// The build generates the structs from the definitions in
// `source/slang/slang-diagnostics.lua`. The file checks the struct of a diagnostic against
// the definition of that diagnostic, which a comment repeats. A check therefore fails when
// the definition that it repeats changes, and the change that edits the definition corrects
// the check.
//
// The file has two parts:
//
// - The first part checks the rules by which the fields of a struct follow from its
//   definition. Those checks are `static_assert` declarations, so a struct that breaks a
//   rule stops the compilation of this file.
// - The second part holds the unit tests, which check what a struct holds when the code
//   has not filled it in, and what a struct gives a diagnostic sink: the messages and the
//   source ranges of its definition, without each secondary span and each note whose range
//   field holds no valid location.
//

#include "slang-remastered/front-end/slang-remastered-diagnostics.h"
#include "slang/slang-diagnostic-infos.h"
#include "unit-test/slang-unit-test.h"

#include <type_traits>

using Slang::DiagnosticSink;
using Slang::GenericDiagnostic;
using Slang::List;
using Slang::Severity;
using Slang::SourceLoc;
using Slang::SourceRange;
using Slang::String;
namespace Diagnostics = SlangRemastered::Diagnostics;

/// Is the type of a field of a struct `ExpectedType`?
///
/// The argument is a pointer to the field as a member of its struct, such as
/// `&Diagnostics::UnknownLanguageVersion::version`. The function reads only the type of
/// the argument.
///
template<typename ExpectedType, typename Struct, typename FieldType>
constexpr bool isFieldOfType(FieldType Struct::*)
{
    return std::is_same_v<ExpectedType, FieldType>;
}

//
// The definition below has a parameter, `version`, and a location, `location`:
//
//     err(
//         "unknown-language-version",
//         15207,
//         "unknown language version",
//         span { loc = "location", message = "unknown language version '~version'" }
//     )
//
// Its struct has a text field for the parameter and a range field for the location.
//

static_assert(isFieldOfType<String>(&Diagnostics::UnknownLanguageVersion::version));
static_assert(isFieldOfType<SourceRange>(&Diagnostics::UnknownLanguageVersion::location));

//
// The definition below uses the name `function` for a location and in two interpolations:
//
//     err(
//         "function-redefinition",
//         30201,
//         "function '~function' already has a body",
//         span { loc = "function:Decl", message = "redeclared here" },
//         note {
//             message = "see previous definition of '~function'",
//             span { loc = "original:Decl" }
//         }
//     )
//
// Its struct has the range field `function`, and the one text field `functionText` for
// both interpolations. No message interpolates `original`, so that location has a range
// field only.
//

static_assert(isFieldOfType<SourceRange>(&Diagnostics::FunctionRedefinition::function));
static_assert(isFieldOfType<String>(&Diagnostics::FunctionRedefinition::functionText));
static_assert(isFieldOfType<SourceRange>(&Diagnostics::FunctionRedefinition::original));

//
// The definition below interpolates the member `type` of the location `expr`:
//
//     err(
//         "expected-function",
//         33070,
//         "expected a function",
//         span { loc = "expr:Expr", message = "expected a function, got '~expr.type'" }
//     )
//
// Its struct has the range field `expr` and the text field `exprType`.
//

static_assert(isFieldOfType<SourceRange>(&Diagnostics::ExpectedFunction::expr));
static_assert(isFieldOfType<String>(&Diagnostics::ExpectedFunction::exprType));

//
// The definition below has a variadic note, whose nested struct the definition names
// `Candidate`:
//
//     err(
//         "ambiguous-overload-for-name-with-args",
//         39999,
//         "ambiguous call to '~name' with arguments of type ~args",
//         span {
//             loc = "expr:Expr",
//             message = "ambiguous call to '~name' with arguments of type ~args"
//         },
//         variadic_note {
//             cpp_name = "Candidate",
//             message = "candidate: ~candidateSignature",
//             span { loc = "candidate:Decl" }
//         }
//     )
//
// Only the variadic note uses `candidateSignature` and `candidate`, so they are fields of
// the nested struct, and the struct of the diagnostic holds the list `candidates`.
//

static_assert(isFieldOfType<String>(&Diagnostics::AmbiguousOverloadForNameWithArgs::name));
static_assert(isFieldOfType<String>(&Diagnostics::AmbiguousOverloadForNameWithArgs::args));
static_assert(isFieldOfType<SourceRange>(&Diagnostics::AmbiguousOverloadForNameWithArgs::expr));
static_assert(isFieldOfType<String>(
    &Diagnostics::AmbiguousOverloadForNameWithArgs::Candidate::candidateSignature));
static_assert(isFieldOfType<SourceRange>(
    &Diagnostics::AmbiguousOverloadForNameWithArgs::Candidate::candidate));
static_assert(isFieldOfType<List<Diagnostics::AmbiguousOverloadForNameWithArgs::Candidate>>(
    &Diagnostics::AmbiguousOverloadForNameWithArgs::candidates));

SLANG_UNIT_TEST(diagnosticStructHoldsNothingBeforeTheCodeFillsItIn, NoRenderApi)
{
    // The struct is that of `ambiguous-overload-for-name-with-args`, whose definition the
    // comment above repeats. It has fields of each kind: a text field, a range field, and
    // a list of nested structs.
    //
    Diagnostics::AmbiguousOverloadForNameWithArgs diagnostic;

    SLANG_CHECK(diagnostic.name.getLength() == 0);
    SLANG_CHECK(!diagnostic.expr.begin.isValid());
    SLANG_CHECK(!diagnostic.expr.end.isValid());
    SLANG_CHECK(diagnostic.candidates.getCount() == 0);

    // The fields of a nested struct have the same defaults.
    //
    Diagnostics::AmbiguousOverloadForNameWithArgs::Candidate candidate;

    SLANG_CHECK(candidate.candidateSignature.getLength() == 0);
    SLANG_CHECK(!candidate.candidate.begin.isValid());
    SLANG_CHECK(!candidate.candidate.end.isValid());
}

/// Make a source range from the raw values of its two locations.
///
/// The tests below need ranges that they can tell apart, and not ranges that lie in a
/// source file, so they make each range from two numbers. A location is valid when its raw
/// value is not zero.
///
static SourceRange makeRange(SourceLoc::RawValue begin, SourceLoc::RawValue end)
{
    return SourceRange(SourceLoc::fromRaw(begin), SourceLoc::fromRaw(end));
}

/// Do two source ranges begin at the same location and end at the same location?
///
static bool areRangesEqual(const SourceRange& left, const SourceRange& right)
{
    return left.begin == right.begin && left.end == right.end;
}

SLANG_UNIT_TEST(diagnosticStructGivesTheMessagesAndTheRangesOfItsDefinition, NoRenderApi)
{
    // The struct is that of `function-redefinition`, whose definition the first part of
    // this file repeats. The definition has a primary span and a note.
    //
    Diagnostics::FunctionRedefinition diagnostic;
    diagnostic.function = makeRange(10, 14);
    diagnostic.functionText = "area";
    diagnostic.original = makeRange(3, 7);
    GenericDiagnostic generic = diagnostic.toGenericDiagnostic();

    SLANG_CHECK(generic.code == 30201);
    SLANG_CHECK(generic.severity == Severity::Error);
    SLANG_CHECK(generic.message == "function 'area' already has a body");
    SLANG_CHECK(areRangesEqual(generic.primarySpan.range, makeRange(10, 14)));
    SLANG_CHECK(generic.primarySpan.message == "redeclared here");
    SLANG_CHECK(generic.secondarySpans.getCount() == 0);

    SLANG_CHECK_ABORT(generic.notes.getCount() == 1);
    SLANG_CHECK(generic.notes[0].message == "see previous definition of 'area'");
    SLANG_CHECK(areRangesEqual(generic.notes[0].span.range, makeRange(3, 7)));
    SLANG_CHECK(generic.notes[0].span.message == "");
}

SLANG_UNIT_TEST(diagnosticStructLeavesOutANoteWhoseRangeIsNotValid, NoRenderApi)
{
    // The struct is that of `function-redefinition` again. This test leaves the range
    // field `original` of the note as it is.
    //
    Diagnostics::FunctionRedefinition diagnostic;
    diagnostic.function = makeRange(10, 14);
    diagnostic.functionText = "area";
    GenericDiagnostic generic = diagnostic.toGenericDiagnostic();

    SLANG_CHECK(generic.notes.getCount() == 0);
}

SLANG_UNIT_TEST(diagnosticStructLeavesOutASecondarySpanWhoseRangeIsNotValid, NoRenderApi)
{
    // The definition of the diagnostic is as follows:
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
    // The second span is a secondary span.
    //
    Diagnostics::ExpectedTokenInPreprocessorExpression diagnostic;
    diagnostic.expectedToken = ")";
    diagnostic.openingToken = "(";
    diagnostic.location = makeRange(20, 21);

    // We first leave the range field of the secondary span as it is.
    //
    GenericDiagnostic generic = diagnostic.toGenericDiagnostic();
    SLANG_CHECK(generic.primarySpan.message == "expected ')' in preprocessor expression");
    SLANG_CHECK(generic.secondarySpans.getCount() == 0);

    // With a valid range, the same struct gives the secondary span.
    //
    diagnostic.openingLoc = makeRange(12, 13);
    generic = diagnostic.toGenericDiagnostic();
    SLANG_CHECK_ABORT(generic.secondarySpans.getCount() == 1);
    SLANG_CHECK(areRangesEqual(generic.secondarySpans[0].range, makeRange(12, 13)));
    SLANG_CHECK(generic.secondarySpans[0].message == "opening '('");
}

SLANG_UNIT_TEST(diagnosticStructGivesOneNoteForEachNestedStruct, NoRenderApi)
{
    // The struct is that of `ambiguous-overload-for-name-with-args`, whose definition the
    // first part of this file repeats. The definition has a variadic note.
    //
    Diagnostics::AmbiguousOverloadForNameWithArgs diagnostic;
    diagnostic.name = "area";
    diagnostic.args = "(int)";
    diagnostic.expr = makeRange(30, 34);
    diagnostic.candidates.add(Diagnostics::AmbiguousOverloadForNameWithArgs::Candidate{
        .candidateSignature = "area(float)",
        .candidate = makeRange(3, 7)});
    diagnostic.candidates.add(Diagnostics::AmbiguousOverloadForNameWithArgs::Candidate{
        .candidateSignature = "area(uint)",
        .candidate = makeRange(8, 9)});
    GenericDiagnostic generic = diagnostic.toGenericDiagnostic();

    SLANG_CHECK(generic.message == "ambiguous call to 'area' with arguments of type (int)");
    SLANG_CHECK_ABORT(generic.notes.getCount() == 2);
    SLANG_CHECK(generic.notes[0].message == "candidate: area(float)");
    SLANG_CHECK(areRangesEqual(generic.notes[0].span.range, makeRange(3, 7)));
    SLANG_CHECK(generic.notes[1].message == "candidate: area(uint)");
    SLANG_CHECK(areRangesEqual(generic.notes[1].span.range, makeRange(8, 9)));
}

SLANG_UNIT_TEST(diagnosticStructShowsTheTextFieldOfAMemberInAMessage, NoRenderApi)
{
    // The struct is that of `expected-function`, whose definition the first part of this
    // file repeats. The message of its span interpolates the member `type` of `expr`.
    //
    Diagnostics::ExpectedFunction diagnostic;
    diagnostic.expr = makeRange(40, 41);
    diagnostic.exprType = "int";
    GenericDiagnostic generic = diagnostic.toGenericDiagnostic();

    SLANG_CHECK(generic.primarySpan.message == "expected a function, got 'int'");
}

SLANG_UNIT_TEST(diagnosticSinkReportsADiagnosticStruct, NoRenderApi)
{
    // The definition of the diagnostic is as follows:
    //
    //     err(
    //         "front-end-cannot-compile-source",
    //         137,
    //         "the '~frontEnd' front end cannot compile source code"
    //     )
    //
    // A default-constructed sink has no writer, so it writes the text of the diagnostic to
    // its `outputBuffer`. The definition has no span, so the text holds no location.
    //
    DiagnosticSink sink;
    sink.diagnose(Diagnostics::FrontEndCannotCompileSource{.frontEnd = "remastered"});

    SLANG_CHECK(sink.getErrorCount() == 1);
    SLANG_CHECK(
        sink.outputBuffer ==
        "error[E00137]: the 'remastered' front end cannot compile source code\n");

    // The struct gives the sink the `DiagnosticInfo` object that
    // `source/slang/slang-diagnostic-infos.h` declares for its diagnostic.
    //
    SLANG_CHECK(
        Diagnostics::FrontEndCannotCompileSource::getInfo() ==
        &Slang::Diagnostics::frontEndCannotCompileSourceInfo);
}
