// unit-test-checker.cpp
//
// This file tests the check of a module of the remastered front end, through
// `checkModule`: the analysis `Signature`, the checking of a type term, the report of a
// fact that depends on itself, and the declarations of the core module.
//
// Each check gives a text to `checkModule`, as a module of one source unit, and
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
#include "slang-remastered/front-end/checker/slang-remastered-module.h"
#include "slang-remastered/front-end/cst/slang-remastered-cst-verifier.h"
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

/// A text that the front end has checked as a module of one source unit, with
/// everything that owns a part of the result.
///
struct CheckedText
{
    /// The source manager that holds the text, and the text of the core module. The sink
    /// refers to it, so it is declared before the sink.
    ///
    SourceManager sourceManager;

    /// The sink that holds the diagnostics of every step.
    ///
    DiagnosticSink sink;

    /// The compile scope that owns the module and the core module.
    ///
    CompileScope compileScope;

    /// The module, as `checkModule` returned it.
    ///
    CheckedModule module;

    /// Check `text` as a module of one source unit.
    ///
    explicit CheckedText(UnownedStringSlice text)
    {
        sourceManager.initialize(nullptr, nullptr);
        sink.init(&sourceManager, nullptr);
        SourceFile* sourceFile = sourceManager.createSourceFileWithString(
            PathInfo::makeFromString("test"),
            String(text));
        SourceView* sourceView = sourceManager.createSourceView(sourceFile, nullptr, SourceLoc());
        const SourceUnit sourceUnit = makePlainSourceUnit(sourceView);
        module = checkModule(compileScope, makeConstArrayView(&sourceUnit, 1), &sink);
    }

    /// Get the problem that a verifier finds in the syntax tree, in the declarations or
    /// in the facts of the module or of the core module, with a word before it that says
    /// which of them it is. The result is an empty string when no verifier finds one.
    ///
    String findProblem() const
    {
        StringBuilder problem;
        for (const SyntaxTree* tree : module.syntax->trees)
        {
            if (!verifySyntaxTree(*tree, problem))
                return String("INVALID TREE: ") + problem.produceString();
        }
        const DeclBinding* const modules[] = {module.binding, compileScope.coreModule};
        for (const DeclBinding* binding : modules)
        {
            if (!verifyDeclarations(binding, problem))
                return String("INVALID DECLARATIONS: ") + problem.produceString();
            if (!verifyAnalyses(binding, compileScope.analyses, problem))
                return String("INVALID FACTS: ") + problem.produceString();
        }
        return String();
    }
};

/// Render the dump, with facts, of each binding of the member scope of the module whose
/// one source unit has the text `text`, on one line, with a space between two dumps.
///
String renderFacts(UnownedStringSlice text)
{
    const CheckedText checked(text);
    const String problem = checked.findProblem();
    if (problem.getLength() != 0)
        return problem;

    DeclDumpOptions options;
    options.analyses = &checked.compileScope.analyses;
    StringBuilder builder;
    for (const DeclBinding* binding : checked.module.binding->content->memberScope->bindings)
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
    const CheckedText checked(text);
    const String problem = checked.findProblem();
    if (problem.getLength() != 0)
        return problem;
    return getDiagnosticIDs(checked.sink);
}

/// Does the text that the sink has written for the module whose one source unit has the
/// text `text` hold `message`?
///
bool doesDiagnosticOutputHold(const char* text, const char* message)
{
    const CheckedText checked{UnownedStringSlice(text)};
    return checked.sink.outputBuffer.getUnownedSlice().indexOf(UnownedStringSlice(message)) >= 0;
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
// # The Core Module
//

// The test `moduleSeesDeclarationsOfCoreModule` checks that a module can name a type of
// the core module without an import, and that a declaration of the module hides one of
// the core module with the same name.
//
SLANG_UNIT_TEST(moduleSeesDeclarationsOfCoreModule, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderFacts,
        "func f(a: Int, b: Float) -> Bool {}",
        "(Func name:f Signature:{(Int, Float) -> Bool} "
        "parameters:[(Param name:a Signature:{Int}) (Param name:b Signature:{Float})])");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(a: Int, b: Float) -> Bool {}", "");

    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct Int { struct Inner {} } @Global var g: Int.Inner;",
        "(Struct name:Int members:[(Struct name:Inner)]) (GlobalVar name:g Signature:{Int.Inner})");

    // The front end cannot find a module that an `import` declaration names yet.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "import other; struct S {}", "31431");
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
