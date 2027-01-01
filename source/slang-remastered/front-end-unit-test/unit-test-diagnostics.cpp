// unit-test-diagnostics.cpp

//
// This file tests the diagnostic structs that `slang-remastered-diagnostics.h` declares.
//
// The build generates the structs from the definitions in
// `source/slang/slang-diagnostics.lua`. The file checks the struct of a diagnostic against
// the definition of that diagnostic, which a comment repeats. A check names a struct and
// one of its fields or lists, so a change to a definition makes a check fail when it
// renames the struct, or when it removes, renames, or moves to another struct a field or
// a list that a check names, or turns such a field from a text field into a range field
// or the reverse. The first unit test also fails when a change alters the order of the
// fields of a struct that the test initializes, or adds a field ahead of one of them,
// and a unit test that names several fields in one initializer stops compiling when a
// change alters the order of those fields. A check of the third part compares what a
// struct gives a diagnostic sink, so it fails when a change alters what it compares: the
// words of a message, which spans and which notes the struct gives, or their order. The
// checks of `function-redefinition` and of `front-end-has-no-preprocessor-output` also fail
// when a change alters the diagnostic ID or the severity of the definition. The change
// then corrects the check and the comment. No check fails for a change to a part that no
// check compares, such as the types that a definition names, so those parts of a comment
// can come to differ from `source/slang/slang-diagnostics.lua`.
//
// The file has three parts:
//
// - The first part checks the names and the types that the fields of a struct get from
//   its definition. Those checks are `static_assert` declarations, so the C++ compiler
//   rejects this file when a struct lacks a field that a check names, or gives the field
//   another type.
// - The second part holds two unit tests, which check the order of the fields of a
//   struct, and what a struct holds when the code has not filled it in.
// - The third part holds the unit tests of the member functions of a struct, which check
//   what a struct gives a diagnostic sink: the messages of the definition of its
//   diagnostic, the ranges of its range fields, and the spans and the notes that the
//   section `# Spans and Notes` of the header describes. No definition gives a note a
//   secondary span, so no unit test covers the secondary spans of a note.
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

//
// The definition below has two variadic spans, whose nested structs the definition names
// `Single` and `Multi`, and it gives types to some of its parameters:
//
//     standalone_note(
//         "report-checkpoint-intermediates",
//         -1,
//         "checkpointing context of ~size:Int bytes associated with: '~func:IRInst'",
//         span { loc = "location" },
//         variadic_span {
//             cpp_name = "Single",
//             loc = "singleLocation",
//             message = "~singleSize:Int bytes (~singleTypeName)"
//         },
//         variadic_span {
//             cpp_name = "Multi",
//             loc = "multiLocation",
//             message = "~multiCount:Int instances of ~multiSize:Int bytes (~multiTypeName)"
//         }
//     )
//
// Each nested struct has the fields that only its own variadic span uses, and the struct
// of the diagnostic holds one list for each of them. A parameter has a text field
// whatever type the definition gives it.
//

static_assert(isFieldOfType<String>(&Diagnostics::ReportCheckpointIntermediates::size));
static_assert(isFieldOfType<String>(&Diagnostics::ReportCheckpointIntermediates::func));
static_assert(isFieldOfType<SourceRange>(&Diagnostics::ReportCheckpointIntermediates::location));
static_assert(
    isFieldOfType<String>(&Diagnostics::ReportCheckpointIntermediates::Single::singleSize));
static_assert(
    isFieldOfType<String>(&Diagnostics::ReportCheckpointIntermediates::Single::singleTypeName));
static_assert(isFieldOfType<SourceRange>(
    &Diagnostics::ReportCheckpointIntermediates::Single::singleLocation));
static_assert(isFieldOfType<List<Diagnostics::ReportCheckpointIntermediates::Single>>(
    &Diagnostics::ReportCheckpointIntermediates::singles));
static_assert(
    isFieldOfType<String>(&Diagnostics::ReportCheckpointIntermediates::Multi::multiCount));
static_assert(isFieldOfType<String>(&Diagnostics::ReportCheckpointIntermediates::Multi::multiSize));
static_assert(
    isFieldOfType<String>(&Diagnostics::ReportCheckpointIntermediates::Multi::multiTypeName));
static_assert(
    isFieldOfType<SourceRange>(&Diagnostics::ReportCheckpointIntermediates::Multi::multiLocation));
static_assert(isFieldOfType<List<Diagnostics::ReportCheckpointIntermediates::Multi>>(
    &Diagnostics::ReportCheckpointIntermediates::multis));

SLANG_UNIT_TEST(diagnosticStructDeclaresItsFieldsInTheDocumentedOrder, NoRenderApi)
{
    //
    // An initializer that names no field gives its values to the fields of a struct in
    // the order of their declarations. Each initializer below lists its values in the
    // order that `slang-remastered-diagnostics.h` documents for the fields, so a struct
    // that declares its fields in another order fails a check, or does not compile.
    //

    // The two ranges only have to differ, so that a check can tell which range field
    // received which. `SourceRange` has no comparison operator, so the checks compare
    // the `begin` of a range.
    //
    const SourceRange firstRange(SourceLoc::fromRaw(1));
    const SourceRange secondRange(SourceLoc::fromRaw(2));

    // The messages of `ambiguous-overload-for-name-with-args` interpolate the parameter
    // `name` before the parameter `args`, and the text fields of both come before the
    // range field of the location `expr`.
    //
    Diagnostics::AmbiguousOverloadForNameWithArgs ambiguousOverload{"name", "args", firstRange};

    SLANG_CHECK(ambiguousOverload.name == "name");
    SLANG_CHECK(ambiguousOverload.args == "args");
    SLANG_CHECK(ambiguousOverload.expr.begin == firstRange.begin);

    // The primary span of `function-redefinition` marks the location `function`, and the
    // span of its note marks the location `original`. The text field `functionText` comes
    // directly after the range field `function`.
    //
    Diagnostics::FunctionRedefinition functionRedefinition{firstRange, "function", secondRange};

    SLANG_CHECK(functionRedefinition.function.begin == firstRange.begin);
    SLANG_CHECK(functionRedefinition.functionText == "function");
    SLANG_CHECK(functionRedefinition.original.begin == secondRange.begin);

    // The text field `exprType` of `expected-function`, which holds the text of a member
    // of the location `expr`, comes directly after the range field `expr` as well.
    //
    Diagnostics::ExpectedFunction expectedFunction{firstRange, "type"};

    SLANG_CHECK(expectedFunction.expr.begin == firstRange.begin);
    SLANG_CHECK(expectedFunction.exprType == "type");

    // A nested struct has the same order: in the nested struct `Single` of
    // `report-checkpoint-intermediates`, the text fields of the parameters `singleSize`
    // and `singleTypeName` come before the range field of the location `singleLocation`.
    //
    Diagnostics::ReportCheckpointIntermediates::Single single{"size", "typeName", firstRange};

    SLANG_CHECK(single.singleSize == "size");
    SLANG_CHECK(single.singleTypeName == "typeName");
    SLANG_CHECK(single.singleLocation.begin == firstRange.begin);
}

SLANG_UNIT_TEST(diagnosticStructHoldsNothingBeforeTheCodeFillsItIn, NoRenderApi)
{
    // The struct is that of `ambiguous-overload-for-name-with-args`. The first part of
    // this file repeats its definition, above the checks of its fields. The struct has
    // text fields, a range field, and a list of nested structs.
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

SLANG_UNIT_TEST(diagnosticStructGivesTheMessagesOfItsDefinitionAndTheRangesOfItsFields, NoRenderApi)
{
    // The struct is that of `function-redefinition`, whose definition the first part of
    // this file repeats. The definition has a primary span and a note.
    //
    const SourceRange functionRange = makeRange(10, 14);
    const SourceRange originalRange = makeRange(3, 7);

    Diagnostics::FunctionRedefinition diagnostic;
    diagnostic.function = functionRange;
    diagnostic.functionText = "area";
    diagnostic.original = originalRange;
    GenericDiagnostic generic = diagnostic.toGenericDiagnostic();

    SLANG_CHECK(generic.code == 30201);
    SLANG_CHECK(generic.severity == Severity::Error);
    SLANG_CHECK(generic.message == "function 'area' already has a body");
    SLANG_CHECK(areRangesEqual(generic.primarySpan.range, functionRange));
    SLANG_CHECK(generic.primarySpan.message == "redeclared here");
    SLANG_CHECK(generic.secondarySpans.getCount() == 0);

    SLANG_CHECK_ABORT(generic.notes.getCount() == 1);
    SLANG_CHECK(generic.notes[0].message == "see previous definition of 'area'");
    SLANG_CHECK(areRangesEqual(generic.notes[0].span.range, originalRange));
    SLANG_CHECK(generic.notes[0].span.message == "");
}

SLANG_UNIT_TEST(diagnosticStructLeavesOutANoteWhoseRangeFieldIsNotSet, NoRenderApi)
{
    // The struct is that of `function-redefinition` again. This test leaves out the range
    // field `original`, which holds the range of the location of the note.
    //
    Diagnostics::FunctionRedefinition diagnostic;
    diagnostic.function = makeRange(10, 14);
    diagnostic.functionText = "area";
    GenericDiagnostic generic = diagnostic.toGenericDiagnostic();

    SLANG_CHECK(generic.notes.getCount() == 0);
}

SLANG_UNIT_TEST(diagnosticStructLeavesOutASecondarySpanWhoseRangeFieldIsNotSet, NoRenderApi)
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
    // The second span is a secondary span of the diagnostic.
    //
    const SourceRange openingRange = makeRange(12, 13);

    Diagnostics::ExpectedTokenInPreprocessorExpression diagnostic;
    diagnostic.expectedToken = ")";
    diagnostic.openingToken = "(";
    diagnostic.location = makeRange(20, 21);

    // We first leave out `openingLoc`, the range field of the secondary span.
    //
    GenericDiagnostic generic = diagnostic.toGenericDiagnostic();
    SLANG_CHECK(generic.primarySpan.message == "expected ')' in preprocessor expression");
    SLANG_CHECK(generic.secondarySpans.getCount() == 0);

    // Once that range field is set, the same struct gives the secondary span.
    //
    diagnostic.openingLoc = openingRange;
    generic = diagnostic.toGenericDiagnostic();
    SLANG_CHECK_ABORT(generic.secondarySpans.getCount() == 1);
    SLANG_CHECK(areRangesEqual(generic.secondarySpans[0].range, openingRange));
    SLANG_CHECK(generic.secondarySpans[0].message == "opening '('");
}

SLANG_UNIT_TEST(diagnosticStructGivesOneNoteForEachElementOfAList, NoRenderApi)
{
    // The struct is that of `ambiguous-overload-for-name-with-args`, whose definition the
    // first part of this file repeats. The definition has a variadic note.
    //
    const SourceRange firstCandidateRange = makeRange(3, 7);
    const SourceRange secondCandidateRange = makeRange(8, 9);

    Diagnostics::AmbiguousOverloadForNameWithArgs diagnostic;
    diagnostic.name = "area";
    diagnostic.args = "(int)";
    diagnostic.expr = makeRange(30, 34);
    diagnostic.candidates.add(Diagnostics::AmbiguousOverloadForNameWithArgs::Candidate{
        .candidateSignature = "area(float)",
        .candidate = firstCandidateRange});
    diagnostic.candidates.add(Diagnostics::AmbiguousOverloadForNameWithArgs::Candidate{
        .candidateSignature = "area(uint)",
        .candidate = secondCandidateRange});

    // The range field of the third element is not set, as for a candidate that no source
    // file declares. The struct gives a note for it all the same, because the code added
    // the element.
    //
    diagnostic.candidates.add(
        Diagnostics::AmbiguousOverloadForNameWithArgs::Candidate{.candidateSignature = "area(T)"});
    GenericDiagnostic generic = diagnostic.toGenericDiagnostic();

    SLANG_CHECK(generic.message == "ambiguous call to 'area' with arguments of type (int)");
    SLANG_CHECK_ABORT(generic.notes.getCount() == 3);
    SLANG_CHECK(generic.notes[0].message == "candidate: area(float)");
    SLANG_CHECK(areRangesEqual(generic.notes[0].span.range, firstCandidateRange));
    SLANG_CHECK(generic.notes[1].message == "candidate: area(uint)");
    SLANG_CHECK(areRangesEqual(generic.notes[1].span.range, secondCandidateRange));
    SLANG_CHECK(generic.notes[2].message == "candidate: area(T)");
    SLANG_CHECK(!generic.notes[2].span.range.begin.isValid());
}

SLANG_UNIT_TEST(diagnosticStructGivesOneSpanForEachElementOfAList, NoRenderApi)
{
    // The struct is that of `report-checkpoint-intermediates`, whose definition the first
    // part of this file repeats. The definition has two variadic spans, `Single` and
    // `Multi`, in that order.
    //
    const SourceRange firstSingleRange = makeRange(55, 56);
    const SourceRange secondSingleRange = makeRange(57, 58);
    const SourceRange multiRange = makeRange(60, 61);

    Diagnostics::ReportCheckpointIntermediates diagnostic;
    diagnostic.size = "48";
    diagnostic.func = "area";
    diagnostic.location = makeRange(50, 54);
    diagnostic.multis.add(Diagnostics::ReportCheckpointIntermediates::Multi{
        .multiCount = "4",
        .multiSize = "8",
        .multiTypeName = "double",
        .multiLocation = multiRange});
    diagnostic.singles.add(Diagnostics::ReportCheckpointIntermediates::Single{
        .singleSize = "16",
        .singleTypeName = "float4",
        .singleLocation = firstSingleRange});
    diagnostic.singles.add(Diagnostics::ReportCheckpointIntermediates::Single{
        .singleSize = "4",
        .singleTypeName = "int",
        .singleLocation = secondSingleRange});
    GenericDiagnostic generic = diagnostic.toGenericDiagnostic();

    // The spans of `Single` come before the span of `Multi`, as in the definition,
    // whatever the order in which the code filled in the two lists, and the spans of one
    // list are in the order of the list.
    //
    SLANG_CHECK(generic.message == "checkpointing context of 48 bytes associated with: 'area'");
    SLANG_CHECK_ABORT(generic.secondarySpans.getCount() == 3);
    SLANG_CHECK(generic.secondarySpans[0].message == "16 bytes (float4)");
    SLANG_CHECK(areRangesEqual(generic.secondarySpans[0].range, firstSingleRange));
    SLANG_CHECK(generic.secondarySpans[1].message == "4 bytes (int)");
    SLANG_CHECK(areRangesEqual(generic.secondarySpans[1].range, secondSingleRange));
    SLANG_CHECK(generic.secondarySpans[2].message == "4 instances of 8 bytes (double)");
    SLANG_CHECK(areRangesEqual(generic.secondarySpans[2].range, multiRange));
}

SLANG_UNIT_TEST(diagnosticStructKeepsADoubleQuoteOfAMessage, NoRenderApi)
{
    // The definition of the diagnostic is as follows:
    //
    //     err(
    //         "token-name-expected",
    //         20006,
    //         "expected token",
    //         span { loc = "location", message = "\"~tokenName\" expected" }
    //     )
    //
    // The message of its span holds two double quotes, which the generated code has to
    // escape in a string literal.
    //
    Diagnostics::TokenNameExpected diagnostic;
    diagnostic.tokenName = ";";
    diagnostic.location = makeRange(70, 71);
    GenericDiagnostic generic = diagnostic.toGenericDiagnostic();

    SLANG_CHECK(generic.primarySpan.message == "\";\" expected");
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
    //         "front-end-has-no-preprocessor-output",
    //         137,
    //         "the '~frontEnd' front end cannot show the result of preprocessing a source file"
    //     )
    //
    // A default-constructed sink has no writer, so it writes the text of the diagnostic to
    // its `outputBuffer`. The definition has no span, so the text holds no location.
    //
    DiagnosticSink sink;
    sink.diagnose(Diagnostics::FrontEndHasNoPreprocessorOutput{.frontEnd = "remastered"});

    SLANG_CHECK(sink.getErrorCount() == 1);
    SLANG_CHECK(
        sink.outputBuffer ==
        "error[E00137]: the 'remastered' front end cannot show the result of preprocessing a "
        "source file\n");

    // The struct gives the sink the `DiagnosticInfo` object that
    // `source/slang/slang-diagnostic-infos.h` declares for its diagnostic.
    //
    SLANG_CHECK(
        Diagnostics::FrontEndHasNoPreprocessorOutput::getInfo() ==
        &Slang::Diagnostics::frontEndHasNoPreprocessorOutputInfo);
}
