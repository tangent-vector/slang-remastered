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
// fields of a struct that the test initializes, or adds a field ahead of one of them.
// The change then corrects the check and the comment. No check fails for another change
// to a definition, such as a change to its diagnostic ID, to its types, or to the words
// of a message around its interpolations, so those parts of a comment can come to differ
// from `source/slang/slang-diagnostics.lua`.
//
// The file has two parts:
//
// - The first part checks the names and the types that the fields of a struct get from
//   its definition. Those checks are `static_assert` declarations, so the C++ compiler
//   rejects this file when a struct lacks a field that a check names, or gives the field
//   another type.
// - The second part holds two unit tests, which check the order of the fields of a
//   struct, and what a struct holds when the code has not filled it in.
//

#include "slang-remastered/front-end/slang-remastered-diagnostics.h"
#include "unit-test/slang-unit-test.h"

#include <type_traits>

using Slang::List;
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
