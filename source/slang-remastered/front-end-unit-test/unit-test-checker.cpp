// unit-test-checker.cpp
//
// This file tests the part of the checker of the remastered front end that computes the
// facts of the analyses, through `checkDeclarations`: the analysis `Signature`, the
// checking of a type term, and the report of a fact that depends on itself.
//
// Each check parses a text, collects, validates and checks its declarations, and
// compares the dump of the declarations with their facts, or the diagnostics, with a
// string that the check states. `slang-remastered-decl-dump.h` describes the dump. The
// functions that render such a string return the problem that `verifySyntaxTree`,
// `verifyDeclarations` or `verifyAnalyses` finds in place of what was asked for, so a
// check that uses one of them is also a check that the syntax tree, the declarations
// and the facts have the properties that those functions check.
//
// A check names a diagnostic by its diagnostic ID. The tests use the following IDs:
//
// | ID    | Diagnostic                                                     |
// |-------|----------------------------------------------------------------|
// | 30015 | Name that no declaration has                                   |
// | 30027 | Name that no member of a module or of a type has               |
// | 30060 | Term that must name a type, and names something else           |
// | 31418 | Field without a type                                           |
// | 31430 | Fact that depends on itself                                    |
// | 31431 | Construct that the compiler does not support yet               |
// | 31432 | Passing mode on a type that is not the type of a parameter     |
// | 31433 | Variable with neither a type nor an initial value              |
// | 39999 | Name that several declarations have, where one is needed       |
//

#include "slang-remastered/front-end-unit-test/unit-test-support.h"
#include "slang-remastered/front-end/checker/slang-remastered-checker.h"
#include "slang-remastered/front-end/checker/slang-remastered-collection.h"
#include "slang-remastered/front-end/checker/slang-remastered-validation.h"
#include "slang-remastered/front-end/hir/slang-remastered-decl-dump.h"
#include "slang-remastered/front-end/hir/slang-remastered-decl-verifier.h"
#include "unit-test/slang-unit-test.h"

using namespace SlangRemastered;
using namespace SlangRemasteredUnitTest;

namespace
{

//
// # Rendering What the Checker Makes of a Text
//

/// A module whose declarations the checker has collected, validated and checked, with
/// everything that owns a part of the result.
///
struct CheckedModule
{
    /// The module as the parser left it. Its sink holds the diagnostics of every step.
    ///
    ParsedModule parsed;

    /// The compile scope that holds the facts about the declarations of the module.
    ///
    CompileScope compileScope;

    /// The binding of the module, which the collection returned.
    ///
    const DeclBinding* moduleBinding = nullptr;

    /// Parse a module whose one source unit has the text `text`, and then collect,
    /// validate and check its declarations.
    ///
    explicit CheckedModule(UnownedStringSlice text)
        : parsed(makeConstArrayView(&text, 1))
    {
        const SyntaxTree* tree = &parsed.sourceUnits[0].tree;
        const ConstArrayView<const SyntaxTree*> trees = makeConstArrayView(&tree, 1);
        moduleBinding =
            collectDeclarations(trees, ConstArrayView<const DeclBinding*>(), parsed.arena);
        validateDeclarations(trees, moduleBinding, &parsed.sink);
        checkDeclarations(compileScope, moduleBinding, &parsed.sink);
    }

    /// Get the problem that a verifier finds in the syntax tree, in the declarations or
    /// in the facts of the module, with a word before it that says which of them it is.
    /// The result is an empty string when no verifier finds one.
    ///
    String findProblem() const
    {
        const String problemOfTree = parsed.findProblem();
        if (problemOfTree.getLength() != 0)
            return problemOfTree;
        StringBuilder problem;
        if (!verifyDeclarations(moduleBinding, problem))
            return String("INVALID DECLARATIONS: ") + problem.produceString();
        if (!verifyAnalyses(moduleBinding, compileScope.analyses, problem))
            return String("INVALID FACTS: ") + problem.produceString();
        return String();
    }
};

/// Render the dump, with facts, of each binding of the member scope of the module whose
/// one source unit has the text `text`, on one line, with a space between two dumps.
///
String renderFacts(UnownedStringSlice text)
{
    const CheckedModule module(text);
    const String problem = module.findProblem();
    if (problem.getLength() != 0)
        return problem;

    DeclDumpOptions options;
    options.analyses = &module.compileScope.analyses;
    StringBuilder builder;
    for (const DeclBinding* binding : module.moduleBinding->content->memberScope->bindings)
    {
        if (builder.getLength() != 0)
            builder << " ";
        dumpDeclBinding(binding, options, builder);
    }
    return builder.produceString();
}

/// Get the diagnostic IDs of the diagnostics that every step reports for the module
/// whose one source unit has the text `text`, in the form of `getDiagnosticIDs`.
///
String getDiagnosticIDsOfModule(UnownedStringSlice text)
{
    const CheckedModule module(text);
    const String problem = module.findProblem();
    if (problem.getLength() != 0)
        return problem;
    return getDiagnosticIDs(module.parsed.sink);
}

/// Does the text that the sink has written for the module whose one source unit has the
/// text `text` hold `message`?
///
bool doesDiagnosticOutputHold(const char* text, const char* message)
{
    const CheckedModule module{UnownedStringSlice(text)};
    return module.parsed.sink.outputBuffer.getUnownedSlice().indexOf(UnownedStringSlice(message)) >=
           0;
}

} // namespace

//
// # The Analysis `Signature`
//

// The test `signatureGivesTypesOfVariables` checks the fact about each kind of variable
// that states its type.
//
SLANG_UNIT_TEST(signatureGivesTypesOfVariables, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} struct S { var a: A; }",
        "(Struct name:A) (Struct name:S members:[(Field name:a Signature:{A})])");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} @Global var g: A; param p: A; @Compile let c: A = 1;",
        "(Struct name:A) (GlobalVar name:g Signature:{A}) (ProgramParam name:p Signature:{A}) "
        "(CompileTimeConstant name:c Signature:{A})");

    // A type can be used before the place at which the source text declares it, and a
    // type can hold a field of its own type.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct S { var a: A; var s: S; } struct A {}",
        "(Struct name:S members:[(Field name:a Signature:{A}) (Field name:s Signature:{S})]) "
        "(Struct name:A)");

    // A property has the type that it states, and a subscript the type of its elements.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A { property p: A { get; } subscript(i: A) -> A { get; } }",
        "(Struct name:A members:[(Property name:p Signature:{A} members:[(GetAccessor)]) "
        "(Subscript Signature:{A} parameters:[(Param name:i Signature:{A})] "
        "members:[(GetAccessor)])])");

    // A case of an `enum` has the type of the `enum`.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "enum E { a, b }",
        "(Enum name:E members:[(EnumCase name:a Signature:{E}) (EnumCase name:b Signature:{E})])");
}

// The test `signatureGivesFunctionTypesOfCallables` checks the function type of a
// function, of an entry point and of a constructor.
//
SLANG_UNIT_TEST(signatureGivesFunctionTypesOfCallables, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} func f(a: A, b: inout A) -> A {}",
        "(Struct name:A) (Func name:f Signature:{(A, inout A) -> A} "
        "parameters:[(Param name:a Signature:{A}) (Param name:b Signature:{A})])");

    // A function without a result type returns nothing, and a `throws` clause states the
    // type of the errors.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} func f() {} func g() throws A {}",
        "(Struct name:A) (Func name:f Signature:{() -> ()}) "
        "(Func name:g Signature:{() throws A -> ()})");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} entry_point main(a: A) {}",
        "(Struct name:A) (EntryPoint name:main Signature:{(A) -> ()} "
        "parameters:[(Param name:a Signature:{A})])");

    // A constructor returns a value of the type that holds it.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct S { struct T { init(s: S) {} } }",
        "(Struct name:S members:[(Struct name:T members:[(Constructor Signature:{(S) -> S.T} "
        "parameters:[(Param name:s Signature:{S})])])])");

    // The generic parameters of a function are in scope in its signature, and its
    // parameters are not.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "func f<T>(a: T) -> T {}",
        "(Generic name:f parameters:[(GenericTypeParam name:T)] "
        "inner:(Func Signature:{(T) -> T} parameters:[(Param name:a Signature:{T})]))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct A {} func f(a: A, b: a) {}", "30015");
}

//
// # Type Terms
//

// The test `typeTermsNameTypes` checks the forms of type term that the checker handles.
//
SLANG_UNIT_TEST(typeTermsNameTypes, NoRenderApi)
{
    // A member of a type is reached through the type, from outside it and from inside
    // it alike.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct S { struct T {} var t: T; } @Global var g: S.T;",
        "(Struct name:S members:[(Struct name:T) (Field name:t Signature:{S.T})]) "
        "(GlobalVar name:g Signature:{S.T})");

    // A type alias is another name for its type, so the type is what a use of the alias
    // denotes.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} typealias B = A; typealias C = B; @Global var g: C;",
        "(Struct name:A) (TypeAlias name:B Signature:{A}) (TypeAlias name:C Signature:{A}) "
        "(GlobalVar name:g Signature:{A})");

    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} @Global var g: (A, (A), ());",
        "(Struct name:A) (GlobalVar name:g Signature:{(A, A, ())})");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} @Global var g: (A, out A) throws A -> A; @Global var h: A -> A;",
        "(Struct name:A) (GlobalVar name:g Signature:{(A, out A) throws A -> A}) "
        "(GlobalVar name:h Signature:{(A) -> A})");
}

// The test `typeTermsReportWhatIsNoType` checks that a term which names no type gives
// one diagnostic, and the error value as the type.
//
SLANG_UNIT_TEST(typeTermsReportWhatIsNoType, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderFacts,
        "@Global var g: Missing;",
        "(GlobalVar name:g Signature:{<error>})");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: Missing;", "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S {} @Global var g: S.Missing;",
        "30027");

    // The checker reports nothing about a term whose part it has already reported.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: Missing.x;", "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "@Global var g: (Missing, Missing);",
        "30015 30015");

    // A function, a variable, an interface and a generic declaration are no types, and
    // neither is an expression.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() {} @Global var g: f;", "30060");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S {} @Global var g: S; @Global var h: g;",
        "30060");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "interface I {} @Global var g: I;", "30060");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct V<T> {} @Global var g: V;", "30060");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: 3;", "30060");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var x: S; } @Global var g: S.x;",
        "30060");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func f() {} @Global var g: f;",
        "expected a type, got function 'f'"));

    // A name that several functions share names no one declaration.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() {} func f(a: ()) {} @Global var g: f;",
        "39999");

    // A passing mode belongs to the type of a parameter alone.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S {} @Global var g: inout S;", "31432");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S {} func f(a: inout S) {}", "");

    // A generic argument list, and a form of type that needs a generic of the core
    // module, are not supported yet.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct V<T> {} @Global var g: V<V>;", "31431");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S {} @Global var g: S[];", "31431");
}

// The test `signatureReportsVariablesWithoutType` checks the variables that state no
// type.
//
SLANG_UNIT_TEST(signatureReportsVariablesWithoutType, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g;", "31433");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g = 1;", "31431");

    // Validation reports a field without a type, and the checker adds nothing.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { var x; }", "31418");
}

//
// # Facts That Depend on Themselves
//

// The test `checkerReportsCyclesOnce` checks that a fact which depends on itself gives
// one diagnostic for the whole cycle, and that the facts of the cycle are complete.
//
SLANG_UNIT_TEST(checkerReportsCyclesOnce, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "typealias A = A;", "31430");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "typealias A = (A, A);", "31430");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "typealias A = B; typealias B = A;", "31430");

    // Two cycles that share a fact are two cycles: here `A` depends on itself through
    // `B` and `C`, and `B` depends on itself through `C`.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "typealias A = B; typealias B = C; typealias C = (A, B);",
        "31430 31430");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "typealias A = B; typealias B = (A, ());",
        "(TypeAlias name:A Signature:{(<error>, ())}) (TypeAlias name:B Signature:{(<error>, "
        "())})");

    // The diagnostic names the fact, and a note names each step of the cycle.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "typealias A = B; typealias B = A;",
        "the type that type alias 'A' names depends on itself"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "typealias A = B; typealias B = A;",
        "the type that type alias 'B' names depends on the type that type alias 'A' names"));

    // A use of a declaration that needs no fact about the declaration is no cycle.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var s: S; func f(s: S) -> S {} } typealias T = S;",
        "");
}
