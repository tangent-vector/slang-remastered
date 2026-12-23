// unit-test-diagnostics.cpp

//
// This file tests the diagnostic structs that `slang-remastered-diagnostics.h` declares.
//
// The build generates the structs from the definitions in
// `source/slang/slang-diagnostics.lua`. The file checks the struct of a diagnostic against
// the definition of that diagnostic, which a comment repeats. The checks depend on four
// things in a definition: the names of its parameters and of its locations, which of
// those names are locations, the names of its nested structs, and the order of all of
// them. A change that alters one of those makes a check fail, and the change then
// corrects the check and the comment. A comment repeats the rest of a definition, such
// as its code and the wording of its messages, so that the definition reads as a whole,
// and no check fails when that part of a comment comes to differ from
// `source/slang/slang-diagnostics.lua`.
//
// The file has three parts:
//
// - The first part checks the names and the types that the fields of a struct get from
//   its definition. Those checks are `static_assert` declarations, so the C++ compiler
//   rejects this file when a struct lacks a field that a check names, or gives the field
//   another type.
// - The second part holds two unit tests, which check the order of the fields of a
//   struct, and what a struct holds when the code has not filled it in.
// - The third part holds a text template and three unit tests, which check the errors
//   that the Lua module of the structs raises for the definitions that the build rejects.
//
// `../front-end/front-end.md` names this file under "Generated Code" for a property of
// the build as well: the file includes `slang-remastered-diagnostics.h`, a header of the
// front end that includes a generated file.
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

    // The first span of `function-redefinition` gives the location `function`, and the
    // span of its note gives the location `original`. The text field `functionText` comes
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

namespace
{

//
// `slang-remastered-diagnostics.lua`, the Lua module that describes the structs, raises
// an error for the three kinds of definition that `slang-remastered-diagnostics.h` says
// the build rejects. No definition of `source/slang/slang-diagnostics.lua` is of any of
// those kinds. The template below therefore writes one definition of each kind, with the
// functions of `source/slang/slang-diagnostics-helpers.lua` that the definitions of that
// file use, and has the module describe the struct of each. It generates a constant for
// each definition, which holds the message of the error. It does the same for one
// definition that the module accepts, for which the constant is empty.
//

#if 0 // FIDDLE TEMPLATE:
% local diagnostic_structs = require("source/slang-remastered/front-end/slang-remastered-diagnostics.lua")
%
% -- Get the message of the error that the module raises for one definition, or
% -- an empty string when the module raises none. `define` adds the definition,
% -- with the helpers that it receives. We load the helpers with `dofile`, so
% -- that each call gets helpers that hold no other definition.
% local function getMessageOfErrorFor(define)
%     local helpers = dofile("source/slang/slang-diagnostics-helpers.lua")
%     define(helpers)
%     local definitions = helpers.process_diagnostics(helpers.diagnostics)
%     local succeeded, message = pcall(diagnostic_structs.describeStruct, definitions[1])
%     if succeeded then
%         return ""
%     end
%     return message
% end
%
% local message_for_member_of_unlisted_parameter = getMessageOfErrorFor(function(helpers)
%     helpers.err(
%         "invalid-declaration",
%         39999,
%         "'~decl:Decl.name' is not valid",
%         helpers.span { loc = "location" }
%     )
% end)
% local message_for_member_outside_variadic_note = getMessageOfErrorFor(function(helpers)
%     helpers.err(
%         "ambiguous-call",
%         39999,
%         "ambiguous call to '~callee.name'",
%         helpers.span { loc = "location" },
%         helpers.variadic_note {
%             cpp_name = "Candidate",
%             message = "candidate",
%             helpers.span { loc = "callee:Decl" }
%         }
%     )
% end)
% local message_for_member_in_first_span_of_variadic_note = getMessageOfErrorFor(function(helpers)
%     helpers.err(
%         "ambiguous-call",
%         39999,
%         "ambiguous call",
%         helpers.span { loc = "location" },
%         helpers.variadic_note {
%             cpp_name = "Candidate",
%             message = "candidate",
%             helpers.span { loc = "callee:Decl", message = "declared as '~callee.name'" }
%         }
%     )
% end)
% local message_for_equal_field_names = getMessageOfErrorFor(function(helpers)
%     helpers.err(
%         "invalid-function",
%         39999,
%         "'~function' is not valid as ~functionText",
%         helpers.span { loc = "function:Decl" }
%     )
% end)
const char* const kMessageForMemberOfUnlistedParameter =
    R"message($(message_for_member_of_unlisted_parameter))message";
const char* const kMessageForMemberOutsideVariadicNote =
    R"message($(message_for_member_outside_variadic_note))message";
const char* const kMessageForMemberInFirstSpanOfVariadicNote =
    R"message($(message_for_member_in_first_span_of_variadic_note))message";
const char* const kMessageForEqualFieldNames =
    R"message($(message_for_equal_field_names))message";
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end-unit-test/unit-test-diagnostics.cpp.fiddle"
#endif // FIDDLE END

} // namespace

SLANG_UNIT_TEST(describeStructRejectsDefinitionThatInterpolatesOnlyMembersOfParameter, NoRenderApi)
{
    // Lua puts the position of the `error` call in front of the message, so the check
    // compares the end of the message.
    //
    SLANG_CHECK(String(kMessageForMemberOfUnlistedParameter)
                    .endsWith("diagnostic 'invalid-declaration' interpolates '~decl.name', and "
                              "it neither interpolates '~decl' itself nor gives 'decl' as the "
                              "location of a span"));
}

SLANG_UNIT_TEST(describeStructRejectsMemberThatMessageOutsideVariadicNoteInterpolates, NoRenderApi)
{
    // Only the variadic note `Candidate` of the definition uses `callee` itself, so the
    // text field `calleeName` would be a field of the nested struct, and the message of
    // the diagnostic interpolates it.
    //
    SLANG_CHECK(String(kMessageForMemberOutsideVariadicNote)
                    .endsWith("diagnostic 'ambiguous-call' interpolates '~callee.name' outside "
                              "the variadic span or note 'Candidate', and it uses 'callee' "
                              "itself only in that span or note"));

    // The message of the first span of a variadic note is one of the messages of the
    // note, so the module raises no error when that message interpolates the member.
    //
    SLANG_CHECK(String(kMessageForMemberInFirstSpanOfVariadicNote) == "");
}

SLANG_UNIT_TEST(describeStructRejectsDefinitionThatGivesTwoFieldsOneName, NoRenderApi)
{
    // The location `function` and the parameter `functionText` of the definition both
    // have the text field `functionText`.
    //
    SLANG_CHECK(String(kMessageForEqualFieldNames)
                    .endsWith("diagnostic 'invalid-function' gives two fields of one struct of "
                              "the remastered front end the name 'functionText'"));
}
