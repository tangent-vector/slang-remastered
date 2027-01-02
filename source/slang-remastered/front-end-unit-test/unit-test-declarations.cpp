// unit-test-declarations.cpp
//
// This file tests the parts of the checker of the remastered front end that work on the
// declarations of a module: the collection, through `collectDeclarations`, the
// validation, through `validateDeclarations`, and the lookup of a name, through
// `lookUpName`.
//
// `unit-test-checker.cpp` tests the checking of declarations, which is the fourth part.
//
// Most checks parse a text, run the collection and the validation on it, and compare
// either the dump of the declarations or the diagnostics with a string that the check
// states. `slang-remastered-decl-dump.h` describes the dump. The section "Rendering
// What the Checker Makes of a Text" holds the functions that render such a string.
// Those that render declarations or diagnostic IDs return the problem that
// `verifySyntaxTree` or `verifyDeclarations` finds in place of what was asked for, so
// a check that uses one of them is also a check that the syntax tree and the
// declarations have the properties that those two functions check. The functions that
// render a lookup, and `doesOutputForSourceContain`, do not verify.
//
// A check names a diagnostic by its diagnostic ID. The tests use the following IDs:
//
// | ID    | Diagnostic                                                     |
// |-------|----------------------------------------------------------------|
// | 30200 | Declaration whose name an earlier declaration has taken        |
// | 31201 | Modifier that the declaration may not carry                    |
// | 31202 | Modifier that an earlier modifier excludes                     |
// | 31400 | Declaration in a scope in which it may not stand               |
// | 31410 | Rate modifier that names no rate of the language               |
// | 31411 | Rate that no declaration with the keyword can have             |
// | 31412 | Declaration that lacks a modifier that it must carry           |
// | 31413 | Result type on a declaration that cannot have one              |
// | 31414 | Effect clause on a declaration that cannot have one            |
// | 31415 | Entry point with an operator for a name                        |
// | 31416 | Operator function with one parameter and no fixity modifier    |
// | 31417 | External label on a parameter                                  |
// | 31418 | Field without a type                                           |
// | 31419 | Extension without a bases clause                               |
// | 31420 | Subscript without a result type                                |
//

#include "slang-remastered/front-end-unit-test/unit-test-support.h"
#include "slang-remastered/front-end/checker/slang-remastered-collection.h"
#include "slang-remastered/front-end/checker/slang-remastered-lookup.h"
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

/// A module whose declarations the checker has collected and validated, with everything
/// that owns a part of the result.
///
struct ValidatedModule
{
    /// The module as the parser left it. Its sink holds the diagnostics of the lexer and
    /// of the parser, and then those of the validation.
    ///
    ParsedModule parsed;

    /// The syntax tree of each source unit of the module.
    ///
    List<const SyntaxTree*> trees;

    /// The binding of the module, which the collection returned.
    ///
    const DeclBinding* moduleBinding = nullptr;

    /// Parse a module with one source unit for each text of `texts`, and then collect
    /// and validate its declarations. The module imports the modules whose bindings
    /// `importedModules` holds.
    ///
    explicit ValidatedModule(
        ConstArrayView<UnownedStringSlice> texts,
        ConstArrayView<const DeclBinding*> importedModules = ConstArrayView<const DeclBinding*>())
        : parsed(texts)
    {
        for (const ParsedSourceUnit& sourceUnit : parsed.sourceUnits)
            trees.add(&sourceUnit.tree);
        const ConstArrayView<const SyntaxTree*> treeView =
            makeConstArrayView(trees.getBuffer(), trees.getCount());
        moduleBinding = collectDeclarations(treeView, importedModules, parsed.arena);
        validateDeclarations(treeView, moduleBinding, &parsed.sink);
    }

    /// Get the problem that `verifySyntaxTree` finds in a tree of the module, or that
    /// `verifyDeclarations` finds in its declarations, with a word before it that says
    /// which of the two it is. The result is an empty string when neither finds one.
    ///
    String findProblem() const
    {
        const String problemOfTree = parsed.findProblem();
        if (problemOfTree.getLength() != 0)
            return problemOfTree;
        StringBuilder problem;
        if (!verifyDeclarations(moduleBinding, problem))
            return String("INVALID DECLARATIONS: ") + problem.produceString();
        return String();
    }
};

/// Render the dump of each binding of the member scope of the module whose source units
/// have the texts `texts`, on one line, with a space between two dumps.
///
String renderMembersOfModule(ConstArrayView<UnownedStringSlice> texts)
{
    const ValidatedModule module(texts);
    const String problem = module.findProblem();
    if (problem.getLength() != 0)
        return problem;

    StringBuilder builder;
    const Scope* memberScope = module.moduleBinding->content->memberScope;
    for (const DeclBinding* binding : memberScope->bindings)
    {
        if (builder.getLength() != 0)
            builder << " ";
        dumpDeclBinding(binding, DeclDumpOptions(), builder);
    }
    return builder.produceString();
}

/// Render the members of the module whose one source unit has the text `text`, as
/// `renderMembersOfModule` does.
///
String renderMembers(UnownedStringSlice text)
{
    const UnownedStringSlice texts[] = {text};
    return renderMembersOfModule(makeConstArrayView(texts));
}

/// Render the dump of the binding of the module whose one source unit has the text
/// `text`.
///
String renderModule(UnownedStringSlice text)
{
    const UnownedStringSlice texts[] = {text};
    const ValidatedModule module(makeConstArrayView(texts));
    const String problem = module.findProblem();
    if (problem.getLength() != 0)
        return problem;

    StringBuilder builder;
    dumpDeclBinding(module.moduleBinding, DeclDumpOptions(), builder);
    return builder.produceString();
}

/// Get the diagnostic IDs of the diagnostics that the lexer, the parser and the
/// validation report for the module whose one source unit has the text `text`, in the
/// form of `getDiagnosticIDs`.
///
String getDiagnosticIDsOfModule(UnownedStringSlice text)
{
    const UnownedStringSlice texts[] = {text};
    const ValidatedModule module(makeConstArrayView(texts));
    const String problem = module.findProblem();
    if (problem.getLength() != 0)
        return problem;
    return getDiagnosticIDs(module.parsed.sink);
}

/// Does the text that the sink has written for the module whose one source unit has the
/// source text `text` contain `message`?
///
bool doesOutputForSourceContain(const char* text, const char* message)
{
    const UnownedStringSlice texts[] = {UnownedStringSlice(text)};
    const ValidatedModule module(makeConstArrayView(texts));
    return module.parsed.sink.outputBuffer.getUnownedSlice().indexOf(UnownedStringSlice(message)) >=
           0;
}

/// Get the scope that the path `path` names in the module of `moduleBinding`.
///
/// `path` holds the names of declarations, with a `/` between two names. The first name
/// is the name of a member of the module, and each further name is the name of a
/// declaration in the innermost scope of the declaration before it: its member scope
/// when it has one, and its parameter scope otherwise. The result is the innermost
/// scope of the last declaration. An empty path names the member scope of the module.
///
/// The path must name a scope: the function asserts that each name is found.
///
const Scope* findScope(const DeclBinding* moduleBinding, UnownedStringSlice path)
{
    const Scope* scope = moduleBinding->content->memberScope;
    while (path.getLength() != 0)
    {
        // The next name runs to the next `/`, or to the end of the path.
        //
        const Index slash = path.indexOf('/');
        const UnownedStringSlice name = slash < 0 ? path : path.head(slash);
        path = slash < 0 ? UnownedStringSlice() : path.tail(slash + 1);

        const ConstArrayView<const DeclBinding*> bindings = findBindingsWithName(*scope, name);
        SLANG_RELEASE_ASSERT(bindings.getCount() != 0);
        const DeclContent* content = getLeafContent(bindings[0]);
        scope = content->memberScope ? content->memberScope : content->parameterScope;
        SLANG_RELEASE_ASSERT(scope);
    }
    return scope;
}

/// Render the result of the lookup of `name` from the scope `startingScope`.
///
/// The rendering is the name of the kind of the result, and then each item after a
/// space. An item is written as the name of the class of its leaf content, a colon, the
/// name of its binding, and its lookup paths between square brackets, with a `|` between
/// two paths. A path is written as one letter for each step: `P` for a step to a parent,
/// and `I` and the index of the imported scope for a step to an imported scope.
///
String renderLookup(const Scope* startingScope, UnownedStringSlice name)
{
    const LookupResult result = lookUpName(startingScope, name);
    StringBuilder builder;
    switch (result.kind)
    {
    case LookupResultKind::NotFound:
        builder << "NotFound";
        break;
    case LookupResultKind::OneItem:
        builder << "OneItem";
        break;
    case LookupResultKind::OverloadSet:
        builder << "OverloadSet";
        break;
    case LookupResultKind::Ambiguous:
        builder << "Ambiguous";
        break;
    }
    for (const LookupItem& item : result.items)
    {
        const DeclContentClass contentClass = getLeafContent(item.binding)->contentClass;
        builder << " " << getDeclContentClassInfo(contentClass).name << ":" << item.binding->name;
        builder << "[";
        for (Index pathIndex = 0; pathIndex < item.paths.getCount(); pathIndex++)
        {
            if (pathIndex != 0)
                builder << "|";
            for (const LookupStep& step : item.paths[pathIndex].steps)
            {
                if (step.kind == LookupStep::Kind::Parent)
                    builder << "P";
                else
                    builder << "I" << step.importedScopeIndex;
            }
        }
        builder << "]";
    }
    return builder.produceString();
}

/// Check that the lookup of `name`, from the scope that `path` names in the module
/// whose one source unit has the text `text`, renders as `expected`. `findScope`
/// describes `path`, and `renderLookup` the rendering. `file` and `line` give the place
/// of the check in the source of the test.
///
void checkLookup(
    const char* text,
    const char* path,
    const char* name,
    const char* expected,
    const char* file,
    int line)
{
    const UnownedStringSlice texts[] = {UnownedStringSlice(text)};
    const ValidatedModule module(makeConstArrayView(texts));
    const Scope* scope = findScope(module.moduleBinding, UnownedStringSlice(path));
    checkEqual(renderLookup(scope, UnownedStringSlice(name)), expected, name, file, line);
}

#define SLANG_CHECK_LOOKUP(text, path, name, expected) \
    checkLookup(text, path, name, expected, __FILE__, __LINE__)

} // namespace

//
// # Collection
//

// The test `collectionCreatesBindingOfModule` checks the binding of a module: its name,
// which comes from the module declaration, and its member scope, which holds the
// declarations of every source unit and none of the declarations of a head.
//
SLANG_UNIT_TEST(collectionCreatesBindingOfModule, NoRenderApi)
{
    SLANG_CHECK_RENDERING(renderModule, "", "(Module)");
    SLANG_CHECK_RENDERING(renderModule, "module m;", "(Module name:m)");
    SLANG_CHECK_RENDERING(
        renderModule,
        "module m; import a; struct S {}",
        "(Module name:m members:[(Struct name:S)])");
    SLANG_CHECK_RENDERING(renderModule, "func f();", "(Module members:[(Func name:f)])");

    const UnownedStringSlice texts[] = {
        UnownedStringSlice::fromLiteral("implementing m; struct A {}"),
        UnownedStringSlice::fromLiteral("module m; include a; struct B {}"),
    };
    checkEqual(
        renderMembersOfModule(makeConstArrayView(texts)),
        "(Struct name:A) (Struct name:B)",
        "the members of a module of two source units",
        __FILE__,
        __LINE__);

    // The binding of a module without a module declaration stands for its first source
    // unit, and the binding of any other module for its module declaration.
    //
    const ValidatedModule moduleOfTwoSourceUnits(makeConstArrayView(texts));
    const DeclBinding* moduleBinding = moduleOfTwoSourceUnits.moduleBinding;
    SLANG_CHECK(moduleBinding->scope == nullptr);
    SLANG_CHECK(moduleBinding->tree == moduleOfTwoSourceUnits.trees[1]);
    SLANG_CHECK(is<CSTModuleDeclaration>(moduleBinding->syntaxNode));

    const UnownedStringSlice textWithoutModuleDeclaration[] = {
        UnownedStringSlice::fromLiteral("struct A {}"),
    };
    const ValidatedModule moduleWithoutName(makeConstArrayView(textWithoutModuleDeclaration));
    SLANG_CHECK(moduleWithoutName.moduleBinding->syntaxNode == moduleWithoutName.trees[0]->root);
    SLANG_CHECK(moduleWithoutName.moduleBinding->nameToken == kNoToken);
}

// The test `collectionCreatesScopesOfTypes` checks the scopes of the declarations of
// types:
//
// - The member scope of a struct, of an interface, of an enum and of an extension
// - The conformances that the bases of a struct give its member scope
// - The conformance requirements that the bases of an associated type give the member
//   scope of an interface
// - The parameter scope that holds the conforming type and the self witness parameter
//   of an interface
// - The two forms of the body of an enum declaration
// - That a type alias has no scope
//
SLANG_UNIT_TEST(collectionCreatesScopesOfTypes, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderMembers,
        "struct S { let x: Int; var y: Int; struct T {} }",
        "(Struct name:S members:[(Field name:x) (Field name:y) (Struct name:T)])");

    // Each base of a struct gives the member scope of the struct a conformance, which
    // has no name. The conformances come before the declarations of the body, in the
    // order of the bases.
    //
    SLANG_CHECK_RENDERING(
        renderMembers,
        "struct S : I, J<Int> { let x: Int; }",
        "(Struct name:S members:[(Conformance) (Conformance) (Field name:x)])");

    // The parameter scope of an interface holds its conforming type and then its
    // self witness parameter, neither of which has a name, and nothing else.
    //
    SLANG_CHECK_RENDERING(
        renderMembers,
        "interface I { associatedtype A; func f(); init(); }",
        "(Interface name:I parameters:[(ConformingTypeParam) (WitnessParam)] "
        "members:[(AssociatedType name:A) (Func name:f) (Constructor)])");

    // Each base of an associated type of an interface states a conformance
    // requirement. Its binding has no name, and stands in the member scope of the
    // interface after the associated type and after the conformance requirements of
    // the bases before it.
    //
    SLANG_CHECK_RENDERING(
        renderMembers,
        "interface I { associatedtype A : J, K; associatedtype B; func f(); }",
        "(Interface name:I parameters:[(ConformingTypeParam) (WitnessParam)] "
        "members:[(AssociatedType name:A) (ConformanceRequirement) (ConformanceRequirement) "
        "(AssociatedType name:B) (Func name:f)])");

    // Each base of an interface states a conformance requirement as well. The
    // conformance requirements of the bases of an interface are the first bindings
    // of its member scope, in the order of the bases, which tells them from those
    // of an associated type.
    //
    SLANG_CHECK_RENDERING(
        renderMembers,
        "interface I : B, C { associatedtype A : J; func f(); }",
        "(Interface name:I parameters:[(ConformingTypeParam) (WitnessParam)] "
        "members:[(ConformanceRequirement) (ConformanceRequirement) (AssociatedType name:A) "
        "(ConformanceRequirement) (Func name:f)])");
    const UnownedStringSlice textsWithBases[] = {
        UnownedStringSlice::fromLiteral("interface I : B, C { associatedtype A : J; func f(); }")};
    const ValidatedModule moduleWithBases(makeConstArrayView(textsWithBases));
    const DeclBinding* interfaceWithBases =
        moduleWithBases.moduleBinding->content->memberScope->bindings[0];
    const DeclContent* contentOfInterface = getLeafContent(interfaceWithBases);
    const ConstArrayView<const DeclBinding*> requirements =
        getRequirementsOfInterface(contentOfInterface);
    SLANG_CHECK(requirements.getCount() == 5);
    SLANG_CHECK(getConformanceRequirementsOfBasesOfInterface(contentOfInterface).getCount() == 2);
    SLANG_CHECK(isConformanceRequirementOfBaseOfInterface(requirements[0]));
    SLANG_CHECK(isConformanceRequirementOfBaseOfInterface(requirements[1]));
    SLANG_CHECK(!isConformanceRequirementOfBaseOfInterface(requirements[3]));
    SLANG_CHECK(
        getDeclarationThatStatesConformanceRequirement(requirements[1]) == interfaceWithBases);
    SLANG_CHECK(getDeclarationThatStatesConformanceRequirement(requirements[3]) == requirements[2]);

    SLANG_CHECK_RENDERING(
        renderMembers,
        "enum E { a, b = 2 }",
        "(Enum name:E members:[(EnumCase name:a) (EnumCase name:b)])");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "enum E { case a; case b = 2; }",
        "(Enum name:E members:[(EnumCase name:a) (EnumCase name:b)])");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "extension S { func f() {} }",
        "(Extension members:[(Func name:f)])");
    SLANG_CHECK_RENDERING(renderMembers, "typealias A = Int;", "(TypeAlias name:A)");
}

// The test `collectionCreatesScopesOfCallables` checks the parameter scope of each kind
// of declaration that has parameters, and the member scope that holds the accessors of
// a property and of a subscript.
//
SLANG_UNIT_TEST(collectionCreatesScopesOfCallables, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderMembers,
        "func f(a: Int, b: Int) -> Int;",
        "(Func name:f parameters:[(Param name:a) (Param name:b)])");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "func +(a: Int, b: Int) -> Int;",
        "(Func name:+ parameters:[(Param name:a) (Param name:b)])");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "entry_point main(@Uniform x: Int) {}",
        "(EntryPoint name:main parameters:[(Param name:x)])");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "struct S { init(x: Int) {} }",
        "(Struct name:S members:[(Constructor parameters:[(Param name:x)])])");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "struct S { property p: Int { get; set(newValue: Int) {} } }",
        "(Struct name:S members:[(Property name:p members:[(GetAccessor) "
        "(SetAccessor parameters:[(Param name:newValue)])])])");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "struct S { subscript(i: Int) -> Int { get; ref; } }",
        "(Struct name:S members:[(Subscript parameters:[(Param name:i)] "
        "members:[(GetAccessor) (RefAccessor)])])");
}

// The test `collectionWrapsGenericDeclarations` checks that a declaration with a generic
// parameters clause has a generic content, whose parameter scope holds the generic
// parameters, with a witness parameter for each constraint, and surrounds the scopes
// of the content that it wraps.
//
SLANG_UNIT_TEST(collectionWrapsGenericDeclarations, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderMembers,
        "struct V<T, let N: Int, each U> { let x: T; }",
        "(Generic name:V parameters:[(GenericTypeParam name:T) (GenericValueParam name:N) "
        "(GenericPackParam name:U)] inner:(Struct members:[(Field name:x)]))");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "func f<T>(a: T) {}",
        "(Generic name:f parameters:[(GenericTypeParam name:T)] "
        "inner:(Func parameters:[(Param name:a)]))");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "extension<T> V<T> {}",
        "(Generic parameters:[(GenericTypeParam name:T)] inner:(Extension))");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "typealias P<T> = V<T>;",
        "(Generic name:P parameters:[(GenericTypeParam name:T)] inner:(TypeAlias))");

    // A constraint that a type parameter states is a witness parameter, without a
    // name, in the scope of the generic parameters. The witness parameters stand
    // after the parameters that the clause declares, in the order of the type
    // parameters that state them.
    //
    SLANG_CHECK_RENDERING(
        renderMembers,
        "func f<T : I, U, V : J<T>>() {}",
        "(Generic name:f parameters:[(GenericTypeParam name:T) (GenericTypeParam name:U) "
        "(GenericTypeParam name:V) (WitnessParam) (WitnessParam)] inner:(Func))");

    // A `where` clause with a conformance proposition has a witness parameter as
    // well. The witness parameters of the `where` clauses stand after those of the
    // type parameters, in the order of the clauses. A `where` clause with another
    // proposition has no binding, and neither has a `where` clause of a declaration
    // without a generic parameters clause.
    //
    SLANG_CHECK_RENDERING(
        renderMembers,
        "func f<T : I, U>() where U : J where T == U where T.A : K {}",
        "(Generic name:f parameters:[(GenericTypeParam name:T) (GenericTypeParam name:U) "
        "(WitnessParam) (WitnessParam) (WitnessParam)] inner:(Func))");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "struct S<T> where T : I {}",
        "(Generic name:S parameters:[(GenericTypeParam name:T) (WitnessParam)] inner:(Struct))");
    SLANG_CHECK_RENDERING(renderMembers, "func f() where Int : I {}", "(Func name:f)");

    // The scopes of a generic function lie one inside another: the parameter scope of
    // the function, then the scope of the generic parameters, then the scope that holds
    // the binding.
    //
    const UnownedStringSlice texts[] = {UnownedStringSlice::fromLiteral("func f<T>(a: T) {}")};
    const ValidatedModule module(makeConstArrayView(texts));
    const Scope* moduleScope = module.moduleBinding->content->memberScope;
    const DeclBinding* binding = moduleScope->bindings[0];
    const DeclContent* genericContent = binding->content;
    const DeclContent* leafContent = getLeafContent(binding);
    SLANG_CHECK(genericContent->contentClass == DeclContentClass::Generic);
    SLANG_CHECK(leafContent->contentClass == DeclContentClass::Func);
    SLANG_CHECK(genericContent->parameterScope->parent == moduleScope);
    SLANG_CHECK(leafContent->parameterScope->parent == genericContent->parameterScope);
    SLANG_CHECK(moduleScope->parent == nullptr);

    // A witness parameter and the type parameter that states its constraint find each
    // other, and the declared parameters of a generic content are its parameters
    // without the witness parameters.
    //
    const UnownedStringSlice constrainedTexts[] = {
        UnownedStringSlice::fromLiteral("func f<T : I, U, V : J<T>>() {}")};
    const ValidatedModule constrainedModule(makeConstArrayView(constrainedTexts));
    const DeclContent* constrainedContent =
        constrainedModule.moduleBinding->content->memberScope->bindings[0]->content;
    const ConstArrayView<const DeclBinding*> parameters =
        constrainedContent->parameterScope->bindings;
    SLANG_CHECK(parameters.getCount() == 5);
    SLANG_CHECK(getDeclaredParamsOfGeneric(constrainedContent).getCount() == 3);
    SLANG_CHECK(findWitnessParamOfTypeParam(parameters[0]) == parameters[3]);
    SLANG_CHECK(findWitnessParamOfTypeParam(parameters[1]) == nullptr);
    SLANG_CHECK(findWitnessParamOfTypeParam(parameters[2]) == parameters[4]);
    SLANG_CHECK(getTypeParamOfWitnessParam(parameters[3]) == parameters[0]);
    SLANG_CHECK(getTypeParamOfWitnessParam(parameters[4]) == parameters[2]);
    SLANG_CHECK(!isWitnessParamOfWhereClause(parameters[3]));

    // The witness parameter of a `where` clause names the clause as the node that it
    // came from, and `doesDeclarationStateWhereClauseWithoutWitnessParam` says whether
    // a declaration states a `where` clause that has none.
    //
    const UnownedStringSlice textsWithWhereClauses[] = {UnownedStringSlice::fromLiteral(
        "func f<T : I>() where T : J {} func g<T>() where T == Int {} func h() where Int : I {}")};
    const ValidatedModule moduleWithWhereClauses(makeConstArrayView(textsWithWhereClauses));
    const ConstArrayView<const DeclBinding*> functions =
        moduleWithWhereClauses.moduleBinding->content->memberScope->bindings;
    const ConstArrayView<const DeclBinding*> parametersOfF =
        functions[0]->content->parameterScope->bindings;
    SLANG_CHECK(parametersOfF.getCount() == 3);
    SLANG_CHECK(findWitnessParamOfTypeParam(parametersOfF[0]) == parametersOfF[1]);
    SLANG_CHECK(isWitnessParamOfWhereClause(parametersOfF[2]));
    SLANG_CHECK(is<CSTWhereClause>(parametersOfF[2]->syntaxNode));
    SLANG_CHECK(!doesDeclarationStateWhereClauseWithoutWitnessParam(functions[0]));
    SLANG_CHECK(doesDeclarationStateWhereClauseWithoutWitnessParam(functions[1]));
    SLANG_CHECK(doesDeclarationStateWhereClauseWithoutWitnessParam(functions[2]));
}

// The test `collectionNestsScopesOfAccessors` checks that the accessors of a subscript
// can reach its parameters: the scope of the accessors lies inside the parameter scope
// of the subscript, and the parameter scope of an accessor inside the scope of the
// accessors.
//
SLANG_UNIT_TEST(collectionNestsScopesOfAccessors, NoRenderApi)
{
    const UnownedStringSlice texts[] = {
        UnownedStringSlice::fromLiteral("struct S { subscript(i: Int) -> Int { set(v: Int) {} } }"),
    };
    const ValidatedModule module(makeConstArrayView(texts));
    const DeclBinding* structBinding = module.moduleBinding->content->memberScope->bindings[0];
    const DeclContent* structContent = structBinding->content;
    const DeclContent* subscriptContent = structContent->memberScope->bindings[0]->content;
    const DeclContent* accessorContent = subscriptContent->memberScope->bindings[0]->content;
    SLANG_CHECK(subscriptContent->parameterScope->parent == structContent->memberScope);
    SLANG_CHECK(subscriptContent->memberScope->parent == subscriptContent->parameterScope);
    SLANG_CHECK(accessorContent->parameterScope->parent == subscriptContent->memberScope);
    SLANG_CHECK(accessorContent->parameterScope->owner == accessorContent);
}

// The test `collectionClassifiesVariables` checks the content class that the keyword
// and the rate modifier of a variable declaration give it.
//
SLANG_UNIT_TEST(collectionClassifiesVariables, NoRenderApi)
{
    SLANG_CHECK_RENDERING(renderMembers, "let x: Int;", "(Field name:x)");
    SLANG_CHECK_RENDERING(renderMembers, "var x: Int;", "(Field name:x)");
    SLANG_CHECK_RENDERING(renderMembers, "@Compile let x = 1;", "(CompileTimeConstant name:x)");
    SLANG_CHECK_RENDERING(renderMembers, "@Link let x: Int;", "(LinkTimeConstant name:x)");
    SLANG_CHECK_RENDERING(renderMembers, "@Strand var x: Int;", "(StrandVar name:x)");
    SLANG_CHECK_RENDERING(renderMembers, "@Group var x: Int;", "(GroupSharedVar name:x)");
    SLANG_CHECK_RENDERING(renderMembers, "@Global var x: Int;", "(GlobalVar name:x)");
    SLANG_CHECK_RENDERING(renderMembers, "@Global let x: Int;", "(GlobalVar name:x)");
    SLANG_CHECK_RENDERING(renderMembers, "param x: Int;", "(ProgramParam name:x)");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "@Specialize param x: Int;",
        "(SpecializationConstant name:x)");

    // Another modifier before the rate modifier changes nothing, and of two rate
    // modifiers the first one counts.
    //
    SLANG_CHECK_RENDERING(renderMembers, "public @Global var x: Int;", "(GlobalVar name:x)");
    SLANG_CHECK_RENDERING(renderMembers, "@Group @Global var x: Int;", "(GroupSharedVar name:x)");

    // A keyword and a rate that state no category give an erroneous variable.
    //
    SLANG_CHECK_RENDERING(renderMembers, "@Bogus let x = 1;", "(ErrorVar name:x)");
    SLANG_CHECK_RENDERING(renderMembers, "@Compile var x = 1;", "(ErrorVar name:x)");
    SLANG_CHECK_RENDERING(renderMembers, "@Uniform let x = 1;", "(ErrorVar name:x)");
    SLANG_CHECK_RENDERING(renderMembers, "@Specialize let x = 1;", "(ErrorVar name:x)");
    SLANG_CHECK_RENDERING(renderMembers, "@Global param x: Int;", "(ErrorVar name:x)");
}

// The test `collectionPassesOverErroneousDeclarations` checks that a declaration that
// the parser could not read gets no binding, and that a declaration that lacks its name
// gets one without a name.
//
SLANG_UNIT_TEST(collectionPassesOverErroneousDeclarations, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderMembers,
        "struct S { ) } func f();",
        "(Struct name:S) (Func name:f)");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "struct S { property p: Int { 1; get; } }",
        "(Struct name:S members:[(Property name:p members:[(GetAccessor)])])");
    SLANG_CHECK_RENDERING(
        renderMembers,
        "struct { let x: Int; }",
        "(Struct members:[(Field name:x)])");
}

//
// # Validation
//

// The test `validationAcceptsDeclarationsInTheirPlaces` checks that the validation
// reports nothing for a declaration of each content class where the language allows it.
//
SLANG_UNIT_TEST(validationAcceptsDeclarationsInTheirPlaces, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "module m; import a;"
        "func f(a: Int) {} entry_point main(@Uniform x: Int) {}"
        "struct S {} enum E { a } interface I {} extension S : I {} typealias A = Int;"
        "struct T : I {}"
        "@Global var g: Int; @Group var s: Int; @Strand var t: Int;"
        "@Compile let c = 1; @Link let l: Int; param p: Int; @Specialize param q: Int;",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S<T, let N: Int, each U> {"
        "  let x: Int; func f() {} static func g() {} init() {}"
        "  property p: Int { get; set; } subscript(i: Int) -> Int { get; ref; }"
        "  struct N {} enum E { case a; } typealias A = Int;"
        "  static @Global var v: Int; @Compile let c = 1; static @Link let l: Int;"
        "}",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {"
        "  associatedtype A; func f(); init(); property p: Int { get; }"
        "  subscript(i: Int) -> Int { get; } @Compile let c: Int;"
        "}",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "extension S : I {"
        "  func f() {} init(x: Int) {} property p: Int { get; }"
        "  struct N {} static @Group var g: Int; @Link let l: Int;"
        "}",
        "");

    // An enum is a nominal type declaration as a struct is, and holds what a struct
    // holds, apart from fields.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E<T> : I {"
        "  case a; func f() {} static func g() {} init() {}"
        "  property p: Int { get; set; } subscript(i: Int) -> Int { get; ref; }"
        "  struct N {} enum F { case b; } typealias A = Int;"
        "  static @Global var v: Int; @Compile let c = 1; static @Link let l: Int;"
        "}",
        "");
}

// The test `validationRejectsMisplacedDeclarations` checks that the validation reports
// a declaration in a scope in which the placement rules give its content class no rule.
//
SLANG_UNIT_TEST(validationRejectsMisplacedDeclarations, NoRenderApi)
{
    // At module scope
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "let x: Int;", "31400");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "init() {}", "31400");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "property p: Int { get; }", "31400");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "associatedtype A;", "31400");

    // In a struct
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { entry_point e() {} }", "31400");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { interface I {} }", "31400");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { extension T {} }", "31400");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { param p: Int; }", "31400");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { associatedtype A; }", "31400");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { associatedtype A : J; }", "31400");

    // In an interface, an extension, an enum and a struct
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "interface I { let x: Int; }", "31400");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "interface I { struct S {} }", "31400");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { static @Global var g: Int; }",
        "31400");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "extension S : I { let x: Int; }", "31400");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "enum E { case a; let x: Int; }", "31400");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { case a; }", "31400");

    // The validation says nothing about the modifiers of a misplaced declaration, and it
    // goes on to the declarations inside it.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "static init() {}", "31400");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { interface I { let x: Int; } }",
        "31400 31400");

    SLANG_CHECK(doesOutputForSourceContain(
        "let x: Int;",
        "field declaration is not allowed inside a module."));
    SLANG_CHECK(doesOutputForSourceContain(
        "enum E { case a; let x: Int; }",
        "field declaration is not allowed inside an 'enum' declaration."));
}

// The test `validationRejectsModifiersThatAreNotAllowed` checks that the validation
// reports a modifier of a class that the rule for the declaration does not list.
//
SLANG_UNIT_TEST(validationRejectsModifiersThatAreNotAllowed, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "public struct S {}", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "internal func f();", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "prefix func -(a: Int) -> Int;", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "public @Global var g: Int;", "");

    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "static struct S {}", "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "static func f();", "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "prefix struct S {}", "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global struct S {}", "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "static @Global var g: Int;", "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "static @Compile let c = 1;", "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "public extension S : I {}", "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { public init() {} }", "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { static let x: Int; }", "31201");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { property p: Int { public get; } }",
        "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "static prefix struct S {}", "31201 31201");

    // The validation judges no attribute.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "[Foo] struct S {}", "");

    SLANG_CHECK(doesOutputForSourceContain(
        "@Global struct S {}",
        "modifier '@Global' is not allowed here."));
}

// The test `validationRejectsModifiersThatExcludeEachOther` checks that the validation
// reports the second of two modifiers of one exclusive class, and that a modifier of a
// class that is not allowed excludes nothing.
//
SLANG_UNIT_TEST(validationRejectsModifiersThatExcludeEachOther, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "public public struct S {}", "31202");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "public internal func f();", "31202");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "prefix postfix func -(a: Int) -> Int;",
        "31202");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global @Group var x: Int;", "31202");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { static static func f() {} }",
        "31202");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "public internal public struct S {}",
        "31202 31202");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "static static struct S {}", "31201 31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "public prefix func -(a: Int) -> Int;", "");

    SLANG_CHECK(doesOutputForSourceContain(
        "public internal func f();",
        "modifier 'internal' is redundant or conflicting with existing modifier 'public'"));
}

// The test `validationRequiresStaticOnVariablesWithStorageRatesInTypes` checks that a variable
// with a storage rate needs `static` inside a type, and that a constant does not.
//
SLANG_UNIT_TEST(validationRequiresStaticOnVariablesWithStorageRatesInTypes, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { @Global var g: Int; }", "31412");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "extension S : I { @Strand var t: Int; }",
        "31412");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { static @Global var g: Int; }", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { @Compile let c = 1; }", "");

    SLANG_CHECK(doesOutputForSourceContain(
        "struct S { @Global var g: Int; }",
        "global variable declaration needs the modifier 'static' inside a 'struct' declaration"));
}

// The test `validationRejectsRatesWithoutCategory` checks the two reports about the rate
// modifier of a variable declaration whose keyword and rate state no category.
//
SLANG_UNIT_TEST(validationRejectsRatesWithoutCategory, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Bogus let x = 1;", "31410");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Compile var x = 1;", "31411");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Uniform let x = 1;", "31411");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global param x: Int;", "31411");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { @Bogus let x = 1; }", "31410");

    SLANG_CHECK(
        doesOutputForSourceContain("@Bogus let x = 1;", "the language has no rate '@Bogus'"));
    SLANG_CHECK(doesOutputForSourceContain(
        "@Compile var x = 1;",
        "a declaration with the keyword 'var' cannot have the rate '@Compile'"));
}

// The test `validationChecksRatesOfParameters` checks that only a parameter of an entry
// point takes a rate modifier, and only one whose rate such a parameter can have.
//
SLANG_UNIT_TEST(validationChecksRatesOfParameters, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "entry_point e(@Uniform a: Int) {}", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "entry_point e(@Global a: Int) {}", "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "entry_point e(@Bogus a: Int) {}", "31410");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(@Uniform a: Int) {}", "31201");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "entry_point e(@Uniform @Uniform a: Int) {}",
        "31202");
}

// The test `validationChecksModifiersOfHeadDeclarations` checks that, of the
// declarations of the head of a source unit, only an `import` takes a modifier, and
// only a visibility modifier.
//
SLANG_UNIT_TEST(validationChecksModifiersOfHeadDeclarations, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "public import a;", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "static import a;", "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "public public import a;", "31202");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "public module m;", "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "module m; public include a;", "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "public implementing m;", "31201");
}

// The test `validationChecksFormOfCallables` checks the rules about the parts of an entry
// point, of a constructor and of a subscript, to each of which the grammar gives the
// signature of a function.
//
SLANG_UNIT_TEST(validationChecksFormOfCallables, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "entry_point e() {}", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "entry_point e() -> Int {}", "31413");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "entry_point e() throws E {}", "31414");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "entry_point +(a: Int, b: Int) {}", "31415");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "entry_point +() throws E -> Int {}",
        "31413 31414 31415");

    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { init() -> S {} }", "31413");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { init() throws E {} }", "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { subscript(i: Int) { get; } }",
        "31420");

    // The validation says nothing about the parts of a misplaced declaration.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "init() -> Int {}", "31400");

    SLANG_CHECK(doesOutputForSourceContain(
        "entry_point e() -> Int {}",
        "entry point declaration cannot have a result type"));
    SLANG_CHECK(doesOutputForSourceContain(
        "struct S { init() -> S {} }",
        "constructor declaration cannot have a result type"));
}

// The test `validationChecksFixityOfFunctions` checks that the validation requires a
// fixity modifier on an operator function with one parameter, and rejects one on any
// other function.
//
SLANG_UNIT_TEST(validationChecksFixityOfFunctions, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "prefix func -(a: Int) -> Int;", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "postfix func ++(a: Int) -> Int;", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func +(a: Int, b: Int) -> Int;", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(a: Int) -> Int;", "");

    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func -(a: Int) -> Int;", "31416");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "prefix func +(a: Int, b: Int) -> Int;",
        "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "prefix func f(a: Int) -> Int;", "31201");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { postfix func f() {} }", "31201");
}

// The test `validationChecksFormOfOtherDeclarations` checks the rules about the label of
// a parameter, the type of a field, and the bases clause of an extension.
//
SLANG_UNIT_TEST(validationChecksFormOfOtherDeclarations, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(label a: Int) {}", "31417");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { subscript(at i: Int) -> Int { set(to v: Int) {} } }",
        "31417 31417");
    SLANG_CHECK(doesOutputForSourceContain(
        "func f(float x: SV_Position) {}",
        "if 'float' is the type of 'x', it belongs after the name and a ':'"));

    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { let x = 1; }", "31418");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { var x: Int = 1; }", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { @Compile let c = 1; }", "");

    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Group var g: Int = 1;", "30623");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Group var g: Int;", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Strand var s: Int = 1;", "");

    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "extension S {}", "31419");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "extension S : I, J {}", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "extension<T> V<T> { func f() {} }", "31419");
}

// The test `validationRejectsRedeclarations` checks that a declaration cannot take a name
// that an earlier declaration of its scope has, unless every declaration with that name
// is overloadable.
//
SLANG_UNIT_TEST(validationRejectsRedeclarations, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S {} struct S {}", "30200");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S {} func S() {}", "30200");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S {} struct S {} struct S {}",
        "30200 30200");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(a: Int, a: Int) {}", "30200");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct V<T, T> {}", "30200");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "enum E { a, a }", "30200");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { let x: Int; let x: Int; }",
        "30200");

    // Functions share a name, and a declaration of an inner scope may reuse a name of
    // an outer scope.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() {} func f(a: Int) {}", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { struct S {} }", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct T<T> { let T: Int; }", "");

    SLANG_CHECK(doesOutputForSourceContain(
        "struct S {} struct S {}",
        "declaration of 'S' conflicts with existing declaration"));
}

//
// # Lookup
//

// The test `lookupWalksScopesOutward` checks that a lookup finds a declaration of the
// starting scope and of each scope around it, with the steps that lead there.
//
SLANG_UNIT_TEST(lookupWalksScopesOutward, NoRenderApi)
{
    const char* text = "struct S { let x: Int; func f(a: Int) {} }"
                       "struct V<T> { func g<U>(b: U) {} }"
                       "func h() {}";
    SLANG_CHECK_LOOKUP(text, "", "S", "OneItem Struct:S[]");
    SLANG_CHECK_LOOKUP(text, "", "x", "NotFound");
    SLANG_CHECK_LOOKUP(text, "S", "x", "OneItem Field:x[]");
    SLANG_CHECK_LOOKUP(text, "S/f", "a", "OneItem Param:a[]");
    SLANG_CHECK_LOOKUP(text, "S/f", "x", "OneItem Field:x[P]");
    SLANG_CHECK_LOOKUP(text, "S/f", "h", "OneItem Func:h[PP]");
    SLANG_CHECK_LOOKUP(text, "S/f", "nothing", "NotFound");

    // The scope of the generic parameters of a declaration lies between the scopes of
    // the declaration and the scope that holds it.
    //
    SLANG_CHECK_LOOKUP(text, "V/g", "b", "OneItem Param:b[]");
    SLANG_CHECK_LOOKUP(text, "V/g", "U", "OneItem GenericTypeParam:U[P]");
    SLANG_CHECK_LOOKUP(text, "V/g", "g", "OneItem Func:g[PP]");
    SLANG_CHECK_LOOKUP(text, "V/g", "T", "OneItem GenericTypeParam:T[PPP]");
    SLANG_CHECK_LOOKUP(text, "V/g", "V", "OneItem Struct:V[PPPP]");
}

// The test `lookupAppliesShadowing` checks which items of a lookup shadow which: a
// declaration that is not overloadable shadows what lies farther out, and an
// overloadable one shadows nothing.
//
SLANG_UNIT_TEST(lookupAppliesShadowing, NoRenderApi)
{
    SLANG_CHECK_LOOKUP(
        "struct x {} struct S { let x: Int; func f(x: Int) {} }",
        "S/f",
        "x",
        "OneItem Param:x[]");
    SLANG_CHECK_LOOKUP(
        "func f() {} struct S { func f(a: Int) {} func f(b: Float) {} func g() {} }",
        "S/g",
        "f",
        "OverloadSet Func:f[P] Func:f[P] Func:f[PP]");
    SLANG_CHECK_LOOKUP(
        "func f() {} struct S { let f: Int; func g() {} }",
        "S/g",
        "f",
        "OneItem Field:f[P]");

    // A function of an inner scope does not shadow a declaration of an outer scope
    // that is not overloadable, and that declaration does not shadow the function, so
    // the name is ambiguous.
    //
    SLANG_CHECK_LOOKUP(
        "struct f {} struct S { func f() {} func g() {} }",
        "S/g",
        "f",
        "Ambiguous Func:f[P] Struct:f[PP]");

    // Of two declarations of one scope that are not both overloadable, neither shadows
    // the other.
    //
    SLANG_CHECK_LOOKUP("struct S {} struct S {}", "", "S", "Ambiguous Struct:S[] Struct:S[]");
}

// The test `lookupReachesImportedModules` checks that a lookup finds a declaration of a
// module that the module imports, one step away from the member scope of the module,
// and that a declaration of the module shadows it.
//
SLANG_UNIT_TEST(lookupReachesImportedModules, NoRenderApi)
{
    const UnownedStringSlice textsOfFirstImport[] = {
        UnownedStringSlice::fromLiteral("struct A {} struct B {} func f() {} struct D {}"),
    };
    const UnownedStringSlice textsOfSecondImport[] = {
        UnownedStringSlice::fromLiteral("struct C {} struct D {} func f(a: Int) {}"),
    };
    const UnownedStringSlice texts[] = {
        UnownedStringSlice::fromLiteral("struct B {} func f(x: Float) {} func g() {}"),
    };
    const ValidatedModule firstImport(makeConstArrayView(textsOfFirstImport));
    const ValidatedModule secondImport(makeConstArrayView(textsOfSecondImport));
    const DeclBinding* importedModules[] = {firstImport.moduleBinding, secondImport.moduleBinding};
    const ValidatedModule module(makeConstArrayView(texts), makeConstArrayView(importedModules));
    SLANG_CHECK(module.findProblem().getLength() == 0);

    const Scope* scope = findScope(module.moduleBinding, UnownedStringSlice("g"));
    auto check = [&](const char* name, const char* expected) {
        checkEqual(
            renderLookup(scope, UnownedStringSlice(name)),
            expected,
            name,
            __FILE__,
            __LINE__);
    };
    check("A", "OneItem Struct:A[PI0]");
    check("C", "OneItem Struct:C[PI1]");
    check("B", "OneItem Struct:B[P]");
    check("D", "Ambiguous Struct:D[PI0] Struct:D[PI1]");
    check("f", "OverloadSet Func:f[P] Func:f[PI0] Func:f[PI1]");
}
