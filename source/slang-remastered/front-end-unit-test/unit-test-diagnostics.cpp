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
//   has not filled it in.
//

#include "slang-remastered/front-end/slang-remastered-diagnostics.h"
#include "unit-test/slang-unit-test.h"

#include <type_traits>

using Slang::List;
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
