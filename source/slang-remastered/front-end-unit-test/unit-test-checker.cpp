// unit-test-checker.cpp
//
// This file tests the check of a module of the remastered front end, through
// `checkModule`. It also tests the reading of what the declaration of an entry point of
// a checked module says about its stage, through `readStageAttributes`, and of what the
// declaration of a parameter of such an entry point says, through
// `readSystemValueAttribute` and `hasUniformRate`. The tests of the check cover these
// parts:
//
// - The analysis `Signature`, and the checking of a type term
// - The analyses `Body` and `Initializer`, with the checking of expressions and
//   statements
// - The generic arguments of a term, and their inference from the arguments of a call
// - The analyses `ConformanceTarget` and `Satisfaction`
// - The constraints of generic type parameters, and the witnesses of those constraints
// - The report of a fact that depends on itself
// - The declarations of the core module
// - The verifier of body nodes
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
// | 20001 | Unexpected token, where the grammar requires another           |
// | 30002 | Division by a constant that is zero                            |
// | 30003 | `break` outside a loop and outside a `switch` statement        |
// | 30004 | `continue` outside a loop                                      |
// | 30006 | `return` without a value in a function that returns one        |
// | 30011 | Assignment to something that cannot be written                 |
// | 30015 | Name that no declaration has                                   |
// | 30019 | Expression of another type than the type that is expected      |
// | 30027 | Name that no member of a module or of a type has               |
// | 30050 | Call of a `[mutating]` function on what the code cannot change |
// | 30060 | Term that must name a type, and names something else           |
// | 30090 | `try` before something that is no call                         |
// | 30091 | `try` before a call of a function that throws nothing          |
// | 30093 | `try` whose thrown error no clause and no caller takes         |
// | 30094 | Call of a function that throws, without `try`                  |
// | 30108 | `break` out of a deferred statement                            |
// | 30109 | `continue` out of a deferred statement                         |
// | 30110 | `return` in a deferred statement                               |
// | 30113 | `throw` whose thrown error would leave a deferred statement    |
// | 30114 | `try` whose thrown error would leave a deferred statement      |
// | 30115 | `throw` whose thrown error no clause and no caller takes       |
// | 30116 | Thrown error of another type than the callable's error type    |
// | 30438 | Wrong number of generic arguments                              |
// | 30602 | Second `default` label in a `switch` statement                 |
// | 30605 | Value that two `case` labels of a `switch` statement state     |
// | 30607 | Subject of a `switch` statement that is no integer or enum     |
// | 30624 | Generic value parameter whose type is no integer and no enum   |
// | 30812 | Base of an enum that is neither an interface nor a type        |
// | 30821 | Tag type of an enum that is not the first base of the enum     |
// | 30900 | Array type or subscript with more than one count or index      |
// | 31418 | Field without a type                                           |
// | 31430 | Fact that depends on itself                                    |
// | 31431 | Construct that the compiler does not support yet               |
// | 31432 | Passing mode on a type that is not the type of a parameter     |
// | 31433 | Variable with neither a type nor an initial value              |
// | 31434 | `this`, a field or a call that needs an instance, without one  |
// | 31435 | Type or module where a value is needed                         |
// | 31436 | Expression statement whose value is lost                       |
// | 31437 | Jump with a label that no statement around it has              |
// | 31438 | Label on a statement of a kind that the jump cannot leave or continue |
// | 31439 | Chain of requirements through conformances that is too long    |
// | 31440 | Type that does not conform as a `where` clause requires        |
// | 31441 | Chain of extension applications that is too long               |
// | 31442 | Term whose value is not known as early as its use requires     |
// | 31443 | Extension application that needs too many further applications |
// | 31444 | Member name that names no elements of a vector                 |
// | 31445 | Term that must name an interface, and names something else     |
// | 32000 | Tag type of an enum that is neither an integer type nor `Bool` |
// | 38021 | Type argument that does not conform to the interface of a constraint |
// | 38100 | Requirement that a struct has no member with the name of       |
// | 38105 | Member that does not satisfy the requirement with its name     |
// | 39999 | Ambiguous name, or call that no one function takes             |
// | 39999 | Generic arguments after a term that names no generic declaration |
// | 40009 | Floating-point literal too large for its type (a warning)      |
// | 40010 | Floating-point literal too close to zero for its type (a warning) |
//

#include "slang-remastered/front-end-unit-test/unit-test-support.h"
#include "slang-remastered/front-end/checker/slang-remastered-module.h"
#include "slang-remastered/front-end/checker/slang-remastered-stage-attributes.h"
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

    /// Get the problem that a verifier finds in the syntax trees of the module, or in
    /// the declarations or the facts of the module or of the core module, with a word
    /// before it that says which of them it is. The result is an empty string when no
    /// verifier finds one.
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

/// Render the dump, with facts, of each conformance of the struct with the name `S` of
/// the module whose one source unit has the text `text`, on one line, with a space
/// between two dumps.
///
String renderConformancesOfS(UnownedStringSlice text)
{
    const CheckedText checked(text);
    const String problem = checked.findProblem();
    if (problem.getLength() != 0)
        return problem;

    const ConstArrayView<const DeclBinding*> bindings = findBindingsWithName(
        *checked.module.binding->content->memberScope,
        UnownedStringSlice("S"));
    if (bindings.getCount() != 1)
        return "NO STRUCT S";

    DeclDumpOptions options;
    options.analyses = &checked.compileScope.analyses;
    StringBuilder builder;
    for (const DeclBinding* member : getLeafContent(bindings[0])->memberScope->bindings)
    {
        if (member->content->contentClass != DeclContentClass::Conformance)
            continue;
        if (builder.getLength() != 0)
            builder << " ";
        dumpDeclBinding(member, options, builder);
    }
    return builder.produceString();
}

/// Find the fact of the analysis `Body` about the function with the name `f` of the
/// module of `checked`: the node of the body of the function.
///
/// Returns null when the module does not have exactly one declaration with that name,
/// and when the declaration has no such fact.
///
const BodyNode* findBodyOfF(const CheckedText& checked)
{
    const ConstArrayView<const DeclBinding*> bindings = findBindingsWithName(
        *checked.module.binding->content->memberScope,
        UnownedStringSlice("f"));
    if (bindings.getCount() != 1)
        return nullptr;
    AnalysisKey key;
    key.analysis = Analysis::Body;
    key.binding = bindings[0];
    const AnalysisResult* result = checked.compileScope.analyses.findResult(key);
    if (!result)
        return nullptr;
    return result->node;
}

/// Render the fact of the analysis `Body` about the function with the name `f` of the
/// module whose one source unit has the text `text`, as `appendBodyNode` writes it.
///
String renderBodyOfF(UnownedStringSlice text)
{
    const CheckedText checked(text);
    const String problem = checked.findProblem();
    if (problem.getLength() != 0)
        return problem;

    const BodyNode* body = findBodyOfF(checked);
    if (!body)
        return "NO BODY OF FUNCTION f";
    StringBuilder builder;
    appendBodyNode(builder, body);
    return builder.produceString();
}

/// Find the first node of the class `nodeClass` at or beneath `node`, in the order of a
/// walk that visits a node before the nodes beneath it. Returns null when there is no
/// such node.
///
const BodyNode* findNodeOfClass(const BodyNode* node, BodyNodeClass nodeClass)
{
    if (node->nodeClass == nodeClass)
        return node;
    for (const BodyNode* child : node->children)
    {
        if (const BodyNode* found = findNodeOfClass(child, nodeClass))
            return found;
    }
    return nullptr;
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

/// Render what `readStageAttributes` reads from the entry point with the name `main` of
/// the module whose one source unit has the text `text`, and what the function reports.
///
/// The rendering has three parts, with a space between two of them:
///
/// - `shader:` and the stage name, `shader:?` for an attribute `[shader(...)]` whose
///   arguments the function could not read, or `shader:-` for an entry point without
///   the attribute
/// - `numthreads:` and the three numbers of the thread group size with commas between
///   them, or `numthreads:-` when the function read no thread group size
/// - `ids:` and the diagnostic IDs of what the function reported, in the form of
///   `getDiagnosticIDs`
///
/// The rendering is a message in capital letters instead when the check of the module
/// reports a diagnostic, or when the module has no entry point with the name `main`.
///
String renderStageAttributesOfMain(UnownedStringSlice text)
{
    CheckedText checked(text);
    const String problem = checked.findProblem();
    if (problem.getLength() != 0)
        return problem;

    // The sink must hold nothing before the call, so that the IDs that we render are
    // those of `readStageAttributes` alone.
    //
    const String diagnosticIDsOfCheck = getDiagnosticIDs(checked.sink);
    if (diagnosticIDsOfCheck.getLength() != 0)
        return String("CHECK REPORTED: ") + diagnosticIDsOfCheck;

    const ConstArrayView<const DeclBinding*> bindings = findBindingsWithName(
        *checked.module.binding->content->memberScope,
        UnownedStringSlice("main"));
    if (bindings.getCount() != 1)
        return "NO DECLARATION main";
    if (getLeafContent(bindings[0])->contentClass != DeclContentClass::EntryPoint)
        return "main IS NO ENTRY POINT";

    const StageAttributes stageAttributes = readStageAttributes(bindings[0], &checked.sink);

    StringBuilder builder;
    builder << "shader:";
    if (!stageAttributes.hasShaderAttribute)
        builder << "-";
    else if (stageAttributes.stageName.getLength() == 0)
        builder << "?";
    else
        builder << stageAttributes.stageName;

    builder << " numthreads:";
    if (!stageAttributes.hasThreadGroupSize)
    {
        builder << "-";
    }
    else
    {
        for (Index axis = 0; axis < kThreadGroupAxisCount; axis++)
        {
            if (axis != 0)
                builder << ",";
            builder << stageAttributes.threadGroupSize[axis];
        }
    }

    builder << " ids:" << getDiagnosticIDs(checked.sink);
    return builder.produceString();
}

/// Render what `readSystemValueAttribute` and `hasUniformRate` read from the first
/// parameter of the entry point with the name `main` of the module whose one source
/// unit has the text `text`, and what the first function reports.
///
/// The rendering has four parts, with a space between two of them:
///
/// - `value:` and the name of the system value, `value:?` for an attribute
///   `[SystemValue(...)]` whose arguments the function could not read, or `value:-` for
///   a parameter without the attribute
/// - `index:` and the index that the attribute states, or `index:-` when it states none
/// - `uniform:yes` for a parameter with the rate modifier `@Uniform`, and `uniform:no`
///   for any other
/// - `ids:` and the diagnostic IDs of what `readSystemValueAttribute` reported, in the
///   form of `getDiagnosticIDs`
///
/// The rendering is a message in capital letters instead when the check of the module
/// reports a diagnostic, or when the module has no entry point with the name `main`
/// that has a parameter.
///
String renderFirstParameterOfMain(UnownedStringSlice text)
{
    CheckedText checked(text);
    const String problem = checked.findProblem();
    if (problem.getLength() != 0)
        return problem;

    // The sink must hold nothing before the call, so that the IDs that we render are
    // those of `readSystemValueAttribute` alone.
    //
    const String diagnosticIDsOfCheck = getDiagnosticIDs(checked.sink);
    if (diagnosticIDsOfCheck.getLength() != 0)
        return String("CHECK REPORTED: ") + diagnosticIDsOfCheck;

    const ConstArrayView<const DeclBinding*> bindings = findBindingsWithName(
        *checked.module.binding->content->memberScope,
        UnownedStringSlice("main"));
    if (bindings.getCount() != 1)
        return "NO DECLARATION main";
    const DeclContent* content = getLeafContent(bindings[0]);
    if (content->contentClass != DeclContentClass::EntryPoint)
        return "main IS NO ENTRY POINT";
    if (content->parameterScope->bindings.getCount() == 0)
        return "main HAS NO PARAMETER";
    const DeclBinding* parameter = content->parameterScope->bindings[0];

    const SystemValueAttribute attribute = readSystemValueAttribute(parameter, &checked.sink);

    StringBuilder builder;
    builder << "value:";
    if (!attribute.hasAttribute)
        builder << "-";
    else if (attribute.name.getLength() == 0)
        builder << "?";
    else
        builder << attribute.name;

    builder << " index:";
    if (attribute.hasIndex)
        builder << attribute.index;
    else
        builder << "-";

    builder << " uniform:" << (hasUniformRate(parameter) ? "yes" : "no");
    builder << " ids:" << getDiagnosticIDs(checked.sink);
    return builder.produceString();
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
// that states its type, and about a property, a subscript and an enum case.
//
SLANG_UNIT_TEST(signatureGivesTypesOfVariables, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} struct S { var a: A; }",
        "(Struct name:A) (Struct name:S members:[(Field name:a Signature:{A})])");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} @Global var g: A; param p: A; @Compile let c: Int = 1;",
        "(Struct name:A) (GlobalVar name:g Signature:{A}) (ProgramParam name:p Signature:{A}) "
        "(CompileTimeConstant name:c Signature:{Int} Initializer:{1})");

    // A variable of each of the other categories has the type that it states as well.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} @Group var s: A; @Strand var t: A; @Link let l: A; @Specialize param k: A;",
        "(Struct name:A) (GroupSharedVar name:s Signature:{A}) (StrandVar name:t Signature:{A}) "
        "(LinkTimeConstant name:l Signature:{A}) (SpecializationConstant name:k Signature:{A})");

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
// function, of an entry point and of a constructor, and that a function that is called
// on an instance takes the instance as its first parameter.
//
SLANG_UNIT_TEST(signatureGivesFunctionTypesOfCallables, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} func f(a: A, b: inout A) -> A {}",
        "(Struct name:A) (Func name:f Signature:{(A, inout A) -> A} Body:{(BlockStmt)} "
        "parameters:[(Param name:a Signature:{A}) (Param name:b Signature:{A})])");

    // A function without a result type returns nothing, and a `throws` clause states the
    // type of the errors.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} func f() {} func g() throws A {}",
        "(Struct name:A) (Func name:f Signature:{() -> ()} Body:{(BlockStmt)}) "
        "(Func name:g Signature:{() throws A -> ()} Body:{(BlockStmt)})");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} entry_point main(a: A) {}",
        "(Struct name:A) (EntryPoint name:main Signature:{(A) -> ()} Body:{(BlockStmt)} "
        "parameters:[(Param name:a Signature:{A})])");

    // A constructor returns a value of the type that holds it.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct S { struct T { init(s: S) {} } }",
        "(Struct name:S members:[(Struct name:T members:[(Constructor Signature:{(S) -> S.T} "
        "Body:{(BlockStmt)} parameters:[(Param name:s Signature:{S})])])])");

    // A function of a struct takes the instance that it is called on as its first
    // parameter, unless it is `static`.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct S { func m(a: Int) {} static func s(a: Int) {} }",
        "(Struct name:S members:[(Func name:m Signature:{(S, Int) -> ()} Body:{(BlockStmt)} "
        "parameters:[(Param name:a Signature:{Int})]) (Func name:s Signature:{(Int) -> ()} "
        "Body:{(BlockStmt)} parameters:[(Param name:a Signature:{Int})])])");

    // A function of an interface that is called on an instance takes an instance of
    // the conforming type of the interface, which the dump shows by its content class
    // because it has no name. A `static` function of an interface takes no instance.
    // The parameter scope of the interface also holds its self witness parameter,
    // whose fact is the proposition that the conforming type conforms to the
    // interface.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I { func m(a: Int) -> Int; static func s(); }",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})] members:["
        "(Func name:m Signature:{(This, Int) -> Int} "
        "parameters:[(Param name:a Signature:{Int})]) (Func name:s Signature:{() -> ()})])");

    // The checker does not check the body of a function that is called on an instance
    // of an interface yet, and reports such a body, once. It checks the body of a
    // `static` function of an interface. It does not compute the function type of a
    // constructor of an interface yet, and reports the constructor, once.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "interface I { func m() {} }", "31431");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "interface I { func m(); }", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "interface I { static func m() {} }", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "interface I { init(a: Int); }", "31431");

    // The generic parameters of a function are in scope in its signature, and its
    // parameters are not.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "func f<T>(a: T) -> T {}",
        "(Generic name:f parameters:[(GenericTypeParam name:T)] inner:(Func Signature:{(T) -> T} "
        "Body:{(BlockStmt)} parameters:[(Param name:a Signature:{T})]))");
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
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func f() {} @Global var g: f;",
        "expected a type, got function 'f'"));

    // A member term means the same where a type is expected as it does elsewhere, so
    // the checker reports `S.x` in a type position as it reports any use of a field
    // without an instance.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var x: S; } @Global var g: S.x;",
        "31434");

    // A name that several functions share is no type either.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() {} func f(a: ()) {} @Global var g: f;",
        "30060");

    // A passing mode belongs to the type of a parameter alone.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S {} @Global var g: inout S;", "31432");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S {} func f(a: inout S) {}", "");

    // A generic declaration without its generic arguments is no type as a generic
    // argument either.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct V<T> {} @Global var g: V<V>;", "30060");

    // A postfix operator after a type forms a type that the checker does not handle
    // yet, as the `*` of a pointer type does.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: Int*;", "31431");

    // A type term that the source text lacks gives the report of the parser alone, and
    // the error value as the type.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: ;", "20001");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "@Global var g: ;",
        "(GlobalVar name:g Signature:{<error>})");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(a: ) {}", "20001");
}

// The test `tupleTermsAreTypesOnlyWhereTypeIsExpected` checks that a tuple term is a
// tuple type where a type is expected and a tuple of values elsewhere, and that a term
// of any other form means the same whether or not a type is expected.
//
SLANG_UNIT_TEST(tupleTermsAreTypesOnlyWhereTypeIsExpected, NoRenderApi)
{
    // A tuple term is a tuple type where a type is expected: as the type of a
    // variable, as a generic argument, and as the base of a subscript that names an
    // array type.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct Box<T> {} @Global var a: (Int, Float); @Global var b: Box<(Int, Float)>; "
        "@Global var c: (Int, Float)[2];",
        "(Generic name:Box parameters:[(GenericTypeParam name:T)] inner:(Struct)) "
        "(GlobalVar name:a Signature:{(Int, Float32)}) "
        "(GlobalVar name:b Signature:{Box<(Int, Float32)>}) "
        "(GlobalVar name:c Signature:{Array<(Int, Float32), 2>})");

    // A tuple term is a tuple of values elsewhere. Where a tuple type with the same
    // number of elements as the term is expected, the checker checks each element
    // against the element type at its position. An integer literal therefore takes the
    // type `Float` where that is the element type, and the checker reports an element
    // that cannot take the element type at its position.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() -> ((Int, Float), Float) { return ((1, 2), 3); }",
        "(BlockStmt (Return (MakeTuple (MakeTuple 1 2) 3)))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> ((Int, Float), Float) { return ((1, 2), 3); }",
        "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> () { return (); }", "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> (Int, Bool) { return (1, 2); }",
        "30019");

    // An expected type that is no tuple type with the same number of elements as the
    // term gives the elements no expected type, and the type of the tuple then does not
    // match the expected type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> (Int, Int) { return (1, 2, 3); }",
        "30019");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Int { return (1, 2); }", "30019");

    // An element of a tuple of values is a value, so a tuple of types is no value.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { let a = (Int, Float); }",
        "31435 31435");

    // An expression is no type, whatever its form, and a tuple with an element that
    // is no type is no tuple type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func h(a: Int) -> Int { return a; } @Global var g: h(1);",
        "30060");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: 1 + 2;", "30060");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: (Int, 3);", "30060");

    // A generic argument is a term like any other, which the checker checks against the
    // classifier of the parameter that takes it. An expression is no type, so a type
    // parameter does not accept one. A tuple of values is no tuple type as a generic
    // argument either.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct Box<T> {} @Global var g: Box<1 + 2>;",
        "30060");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct Box<T> {} @Global var g: Box<true>;",
        "30060");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct Box<T> {} @Global var g: Box<(1, 2)>;",
        "30060 30060");

    // A function type is a type wherever its term stands, so it is no value.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { let a = (Int) -> Float; }",
        "31435");
}

// The test `vectorsAndBuffersHaveElements` checks the elements of a vector that a
// subscript or a member name names, and the elements of a buffer that a subscript
// names.
//
SLANG_UNIT_TEST(vectorsAndBuffersHaveElements, NoRenderApi)
{
    // One letter names one element of a vector, which is an `Element` with a constant
    // index, and a place when the vector is one. The letters of `rgba` name the same
    // elements as those of `xyzw`.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(v: float3) { var w = v; let a = v.x; let b = v.b; w.y = 1.0; }",
        "(BlockStmt (LocalVar w:Vector<Float32, 3> (Read v)) "
        "(LocalLet a:Float32 (Read (Element v 0))) "
        "(LocalLet b:Float32 (Read (Element v 2))) "
        "(Write (Element w 1) 1))");

    // Two to four letters name a vector of those elements, which is a `Swizzle` of the
    // value of the vector, and no place.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(v: float3) { let a = v.zyx; let b = v.rg; let c = v.xxyy; }",
        "(BlockStmt (LocalLet a:Vector<Float32, 3> (Swizzle (Read v) 2 1 0)) "
        "(LocalLet b:Vector<Float32, 2> (Swizzle (Read v) 0 1)) "
        "(LocalLet c:Vector<Float32, 4> (Swizzle (Read v) 0 0 1 1)))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(v: float3) { var w = v; w.zyx = v; }",
        "30011");

    // A name with letters of both sets, with a letter of an element that the vector
    // lacks, with more than four letters, or with another letter names no elements.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(v: float3) { let a = v.xr; }", "31444");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(v: float3) { let a = v.w; }", "31444");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(v: float3) { let a = v.xyzxy; }",
        "31444");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(v: float3) { let a = v.q; }", "31444");

    // A subscript names an element of a vector as it names one of an array, and its
    // index has an integer type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(v: int4, i: uint, k: int) { var w = v; let a = v[i]; w[k] = 2; }",
        "(BlockStmt (LocalVar w:Vector<Int, 4> (Read v)) "
        "(LocalLet a:Int (Read (Element v (Read i)))) "
        "(Write (Element w (Read k)) 2))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(v: float3) { let a = v[1.0]; }",
        "30019");

    // A subscript names an element of a buffer, which is a `BufferElement`. The element
    // of an `RWStructuredBuffer` is a place, and the element of a `StructuredBuffer` is
    // a value.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "param rw : RWStructuredBuffer<float>; param ro : StructuredBuffer<int>; "
        "func f(i: uint, k: int) { let a = rw[i]; let b = ro[k]; rw[k] = 3.0; }",
        "(BlockStmt (LocalLet a:Float32 (Read (BufferElement (Read rw) (Read i)))) "
        "(LocalLet b:Int (BufferElement (Read ro) (Read k))) "
        "(Write (BufferElement (Read rw) (Read k)) 3))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "param ro : StructuredBuffer<int>; func f(k: int) { ro[k] = 1; }",
        "30011");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "param rw : RWStructuredBuffer<float>; func f() { let a = rw[true]; }",
        "30019");

    // A vector and a buffer take one index, and the checker reports several indices
    // after either as not supported.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(v: float3) { let a = v[0, 1]; }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "param rw : RWStructuredBuffer<float>; func f() { let a = rw[0, 1]; }",
        "31431");
}

// The test `parameterGroupsStandWhereTheirElementsDo` checks the terms that use the
// element of a parameter group in place of the group: a member term and a subscript
// term whose base is a parameter group, a term by whose type the checker chooses what
// the source text means, and a parameter group where a value of the type of its element
// is expected.
//
SLANG_UNIT_TEST(parameterGroupsStandWhereTheirElementsDo, NoRenderApi)
{
    // A member term whose base is a parameter group names a member of the element of
    // the group, which is a `ParameterGroupElement`, and a subscript term whose base is
    // a parameter group applies to that element.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct S { var n : Int; var t : Int[4]; } "
        "param c : ConstantBuffer<S>; param p : ParameterBlock<Int[4]>; "
        "func f() { let a = c.n; let b = c.t[1]; let d = p[2]; }",
        "(BlockStmt (LocalLet a:Int (Read (Member (ParameterGroupElement (Read c)) n))) "
        "(LocalLet b:Int (Read (Element (Member (ParameterGroupElement (Read c)) t) 1))) "
        "(LocalLet d:Int (Read (Element (ParameterGroupElement (Read p)) 2))))");

    // Where the checker chooses by the type of a term what the source text means, it
    // uses the element of a term that is a parameter group: for the value that decides
    // the type of a conditional, for an argument of a call of a vector type, for an
    // index, for the sequence of a `for`-`in` statement, for the subject of a `switch`
    // statement and for the operand of a `throw` term.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "param i : ConstantBuffer<Int>; param v : ConstantBuffer<float2>; "
        "func f(b: Bool) { let a = b ? i : 2; let c = b ? 2 : i; let d = float3(v, 0.0); }",
        "(BlockStmt "
        "(LocalLet a:Int (Conditional (Read b) (Read (ParameterGroupElement (Read i))) 2)) "
        "(LocalLet c:Int (Conditional (Read b) 2 (Read (ParameterGroupElement (Read i))))) "
        "(LocalLet d:Vector<Float32, 3> "
        "(MakeVector (Read (ParameterGroupElement (Read v))) 0)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "param i : ConstantBuffer<UInt8>; func f(v: Int[4]) { let a = v[i]; }",
        "(BlockStmt "
        "(LocalLet a:Int (Read (Element v (Read (ParameterGroupElement (Read i)))))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "param i : ConstantBuffer<Int>; param t : ConstantBuffer<Int[4]>; "
        "func f() { for (x in t) {} switch (i) { default: break; } }",
        "(BlockStmt (ForIn x:Int (Read (ParameterGroupElement (Read t))) (BlockStmt)) "
        "(Switch (Read (ParameterGroupElement (Read i))) (SwitchCase (BlockStmt (Break)))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "enum E { A } param e : ConstantBuffer<E>; func f() throws E { throw e; }",
        "(BlockStmt (Throw (Read (ParameterGroupElement (Read e)))))");

    // Each of those terms goes into a parameter group that is the element of another,
    // and so does the inference of a generic argument from an argument.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct S { var n : Int; var t : Int[4]; } "
        "param p : ParameterBlock<ConstantBuffer<S>>; "
        "param q : ParameterBlock<ConstantBuffer<Int>>; "
        "param r : ParameterBlock<ConstantBuffer<Int[4]>>; "
        "func g<T>(x: T) -> T { return x; } "
        "func f() { let a = p.n; let b = p.t[q]; let d = g(q); "
        "for (x in r) {} switch (q) { default: break; } }",
        "(BlockStmt (LocalLet a:Int (Read (Member "
        "(ParameterGroupElement (Read (ParameterGroupElement (Read p)))) n))) "
        "(LocalLet b:Int (Read (Element (Member "
        "(ParameterGroupElement (Read (ParameterGroupElement (Read p)))) t) "
        "(Read (ParameterGroupElement (Read (ParameterGroupElement (Read q)))))))) "
        "(LocalLet d:Int (Call g<Int> "
        "(Read (ParameterGroupElement (Read (ParameterGroupElement (Read q))))))) "
        "(ForIn x:Int (Read (ParameterGroupElement (Read (ParameterGroupElement (Read r))))) "
        "(BlockStmt)) "
        "(Switch (Read (ParameterGroupElement (Read (ParameterGroupElement (Read q))))) "
        "(SwitchCase (BlockStmt (Break)))))");

    // A parameter group stands where a value of the type of its element is expected. So
    // does a parameter group whose element is a parameter group of such a value, as `p`
    // is.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "param c : ConstantBuffer<Int>; param p : ParameterBlock<ConstantBuffer<Int>>; "
        "func g(x: Int) -> Int { return x; } "
        "func f() { let a : Int = c; let b : Int = p; let d = g(c); }",
        "(BlockStmt (LocalLet a:Int (Read (ParameterGroupElement (Read c)))) "
        "(LocalLet b:Int "
        "(Read (ParameterGroupElement (Read (ParameterGroupElement (Read p)))))) "
        "(LocalLet d:Int (Call g (Read (ParameterGroupElement (Read c))))))");

    // A parameter whose declared type is a generic parameter without a generic argument
    // takes the element of a parameter group, as an operator does. A parameter with any
    // other declared type takes the parameter group itself when that type matches the
    // type of the group, as `ConstantBuffer<T>` matches `ConstantBuffer<Int>`.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "param c : ConstantBuffer<Int>; "
        "func g<T>(x: T) -> T { return x; } "
        "func h<T>(x: ConstantBuffer<T>) -> T { return x; } "
        "func f() { let a = c + 1; let b = g(c); let d = h(c); let e = c; }",
        "(BlockStmt "
        "(LocalLet a:Int (Call +<Int> (Read (ParameterGroupElement (Read c))) 1)) "
        "(LocalLet b:Int (Call g<Int> (Read (ParameterGroupElement (Read c))))) "
        "(LocalLet d:Int (Call h<Int> (Read c))) "
        "(LocalLet e:ConstantBuffer<Int> (Read c)))");

    // A declared type that a generic argument has settled takes the parameter group
    // when it is that type: the generic argument that the call states, the one that an
    // earlier argument has given, and the one of a generic type around the function. A
    // declared type that matches the type of an element inside a parameter group takes
    // that element: `ConstantBuffer<T>` takes the `ConstantBuffer<Int>` inside `p`.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "param c : ConstantBuffer<Int>; param a : ConstantBuffer<Int>[2]; "
        "param p : ParameterBlock<ConstantBuffer<Int>>; "
        "func g<T, U>(x: T, y: U) {} func h<T>(items: T[2], one: T) {} "
        "func k<T>(x: ConstantBuffer<T>) {} "
        "struct Box<G> { func m<T>(g: G, x: T) {} } "
        "func f(b: Box<ConstantBuffer<Int>>) { g<ConstantBuffer<Int>>(c, 1); h(a, a[0]); "
        "k(p); b.m(c, c); }",
        "(BlockStmt (ExprStmt (Call g<ConstantBuffer<Int>, Int> (Read c) 1)) "
        "(ExprStmt (Call h<ConstantBuffer<Int>> (Read a) (Read (Element a 0)))) "
        "(ExprStmt (Call k<Int> (Read (ParameterGroupElement (Read p))))) "
        "(ExprStmt (Call Box<ConstantBuffer<Int>>.m<Int> (Read b) (Read c) "
        "(Read (ParameterGroupElement (Read c))))))");

    // The element of a parameter group is a place that allows reading alone. The
    // checker therefore reports an assignment to a field of the element, and reports a
    // parameter group as the argument of an `inout` parameter, which writes the place
    // that it takes.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var n : Int; } param c : ConstantBuffer<S>; func f() { c.n = 1; }",
        "30011");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "param c : ConstantBuffer<Int>; func g(x: inout Int) {} func f() { g(c); }",
        "30047");

    // A parameter group converts to its own type and to what its element converts to,
    // and to nothing else. A parameter group type has no member, and a parameter group
    // has no member that its element lacks.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "param c : ConstantBuffer<Int>; func f() { let a : Bool = c; }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var n : Int; } param c : ConstantBuffer<S>; "
        "func f() { let a = ConstantBuffer<S>.n; }",
        "30027");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var n : Int; } param c : ConstantBuffer<S>; func f() { let a = c.m; }",
        "30027");
}

// The test `byteAddressBuffersLoadAndStoreValues` checks the calls of the functions
// that the two byte address buffer types of the core module declare.
//
SLANG_UNIT_TEST(byteAddressBuffersLoadAndStoreValues, NoRenderApi)
{
    // A call of a function that loads states the type of the value as a generic
    // argument, and its location has any integer type. The `Load` that loads a `UInt`
    // is the exception: it has no generic parameter, and its location is an `Int` or a
    // `UInt`. A call of a function that stores takes the type of the value from its
    // argument when it states no generic argument, and a last argument can state an
    // alignment.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "param b : RWByteAddressBuffer; "
        "func f(i: Int, u: UInt64) { let a = b.Load(i); let c = b.Load<Float>(u); "
        "let d = b.LoadAligned<Int>(8, 4); b.Store(4, c); b.Store<UInt>(u, a, 4); "
        "b.StoreAligned(0, d); }",
        "(BlockStmt (LocalLet a:UInt (Call RWByteAddressBuffer.Load (Read b) (Read i))) "
        "(LocalLet c:Float32 "
        "(Call RWByteAddressBuffer.Load<Float32, UInt64> (Read b) (Read u))) "
        "(LocalLet d:Int (Call RWByteAddressBuffer.LoadAligned<Int, Int> (Read b) 8 4)) "
        "(ExprStmt (Call RWByteAddressBuffer.Store<Float32, Int> (Read b) 4 (Read c))) "
        "(ExprStmt "
        "(Call RWByteAddressBuffer.Store<UInt, UInt64> (Read b) (Read u) (Read a) 4)) "
        "(ExprStmt (Call RWByteAddressBuffer.StoreAligned<Int, Int> (Read b) 0 (Read d))))");

    // `Load2`, `Load3` and `Load4` load a vector of `UInt`, from a location of any
    // integer type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "param b : ByteAddressBuffer; "
        "func f(i: Int16, u: UInt64) { let a = b.Load2(i); let c = b.Load3(u); "
        "let d = b.Load4(0); }",
        "(BlockStmt "
        "(LocalLet a:Vector<UInt, 2> (Call ByteAddressBuffer.Load2<Int16> (Read b) (Read i))) "
        "(LocalLet c:Vector<UInt, 3> (Call ByteAddressBuffer.Load3<UInt64> (Read b) (Read u))) "
        "(LocalLet d:Vector<UInt, 4> (Call ByteAddressBuffer.Load4<Int> (Read b) 0)))");

    // A call that states the generic argument `UInt` means the `Load` whose first
    // generic parameter is the type of its value, and not the `Load` that loads a
    // `UInt`, which has no generic parameter. The checker reports a call of the latter
    // whose location is neither an `Int` nor a `UInt`.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "param b : ByteAddressBuffer; func f() { let a = b.Load<UInt>(0); let c = b.Load(0); }",
        "(BlockStmt (LocalLet a:UInt (Call ByteAddressBuffer.Load<UInt, Int> (Read b) 0)) "
        "(LocalLet c:UInt (Call ByteAddressBuffer.Load (Read b) 0)))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "param b : ByteAddressBuffer; func f(i: Int16) { let a = b.Load(i); }",
        "39999");

    // A buffer that a program only reads declares no function that stores, and a
    // location is no floating-point number.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "param b : ByteAddressBuffer; func f() { b.Store(0, 1); }",
        "30027");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "param b : ByteAddressBuffer; func f() { let a = b.Load<Int>(1.5); }",
        "38021");
}

// The test `scalarTypesConvertThroughConstructors` checks the type `UInt`, and the
// constructors of the scalar types. A constructor of a scalar type of numbers converts
// a value of one of those types or a truth value, and the constructor of `Bool`
// converts a value of a scalar type of numbers.
//
SLANG_UNIT_TEST(scalarTypesConvertThroughConstructors, NoRenderApi)
{
    // An integer literal takes the type `UInt` where that is the type that is expected,
    // and the operators of `UInt` take two values of that type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(i: uint) { let u : uint = 7; let q = i + 1; let r = i < 3; }",
        "(BlockStmt (LocalLet u:UInt 7) (LocalLet q:UInt (Call +<UInt> (Read i) 1)) "
        "(LocalLet r:Bool (Call <<UInt> (Read i) 3)))");

    // Each of `Int`, `UInt` and `Float` has a constructor from a value of each of the
    // three types. A call of one of the types with a value of that type is an explicit
    // coercion, which is the value itself and calls no constructor.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(i: uint, k: int) { let n = int(i); let m = float(k); let p = uint(2.5); }",
        "(BlockStmt (LocalLet n:Int (Call Int.<Constructor><UInt> (Read i))) "
        "(LocalLet m:Float32 (Call Float32.<Constructor><Int> (Read k))) (LocalLet "
        "p:UInt (Call UInt.<Constructor><Float32> 2.5)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(i: uint, k: int, x: float) { let a = int(k); let b = int(x); let c = uint(i); "
        "let d = uint(k); let e = float(i); let g = float(x); }",
        "(BlockStmt (LocalLet a:Int (Read k)) (LocalLet b:Int (Call "
        "Int.<Constructor><Float32> (Read x))) (LocalLet c:UInt (Read i)) (LocalLet "
        "d:UInt (Call UInt.<Constructor><Int> (Read k))) (LocalLet e:Float32 (Call "
        "Float32.<Constructor><UInt> (Read i))) (LocalLet g:Float32 (Read x)))");

    // A literal that can have the type of the call is an explicit coercion as well: the
    // literal has that type, with the number that it states. A literal that cannot have
    // the type is converted by a constructor, from its default type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() { let a = Double(0.1); let b = UInt8(9); let c = Float(1); let d = Int(2.5); }",
        "(BlockStmt (LocalLet a:Float64 0.1) (LocalLet b:UInt8 9) (LocalLet c:Float32 "
        "1) (LocalLet d:Int (Call Int.<Constructor><Float32> 2.5)))");

    // A call of `Bool` with a truth value is that value. `Bool` has a constructor from
    // a value of each scalar type of numbers, and each of those types has a constructor
    // from a truth value.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(b: Bool) { let a = Bool(b); }",
        "(BlockStmt (LocalLet a:Bool (Read b)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(i: Int, x: Float, b: Bool) { let a = Bool(i); let c = bool(x); let d = Int(b); "
        "let e = float(b); }",
        "(BlockStmt (LocalLet a:Bool (Call Bool.<Constructor><Int> (Read i))) "
        "(LocalLet c:Bool (Call Bool.<Constructor><Float32> (Read x))) "
        "(LocalLet d:Int (Call Int.<Constructor> (Read b))) "
        "(LocalLet e:Float32 (Call Float32.<Constructor> (Read b))))");

    // A truth value and a number convert to each other through those constructors
    // alone, so the checker reports one where the other is expected.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(b: Bool) { let a : Int = b; }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(i: Int) { let a : Bool = i; }",
        "30019");

    // Each scalar type of numbers has a constructor from a value of each such type,
    // under each of its names.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(i: Int8, x: Double) { let a = Int64(i); let b = UInt8(x); let c = Half(i); "
        "let d = double(x); let e = uintptr_t(7); }",
        "(BlockStmt (LocalLet a:Int64 (Call Int64.<Constructor><Int8> (Read i))) "
        "(LocalLet b:UInt8 (Call UInt8.<Constructor><Float64> (Read x))) (LocalLet "
        "c:Float16 (Call Float16.<Constructor><Int8> (Read i))) (LocalLet d:Float64 "
        "(Read x)) (LocalLet e:UIntPtr 7))");

    // The checker converts no value of a scalar type to another scalar type without
    // such a call.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(i: uint) { let k : int = i; }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(i: Int32) { let k : Int = i; }",
        "30019");
}

// The test `incrementsAndDecrementsChangePlaces` checks the increment and decrement
// operators.
//
SLANG_UNIT_TEST(incrementsAndDecrementsChangePlaces, NoRenderApi)
{
    // An increment or a decrement is a call of a function of the core module on a
    // place, before its operand or after it, for each scalar type of numbers. These
    // checks use `Int`, `UInt` and `Float`. A statement can drop its value.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int) -> Int { var i = a; let b = i++; let c = --i; i++; return b + c; }",
        "(BlockStmt (LocalVar i:Int (Read a)) (LocalLet b:Int (Call ++<Int> i)) "
        "(LocalLet c:Int (Call --<Int> i)) (ExprStmt (Call ++<Int> i)) (Return (Call "
        "+<Int> (Read b) (Read c))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Float, u: UInt) { var x = a; var w = u; x--; ++w; }",
        "(BlockStmt (LocalVar x:Float32 (Read a)) (LocalVar w:UInt (Read u)) "
        "(ExprStmt (Call --<Float32> x)) (ExprStmt (Call ++<UInt> w)))");

    // The operand is a place that the code can change, of a scalar type of numbers.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(a: Int) { a++; }", "30047");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(a: Bool) { var x = a; x++; }", "38021");
}

// The test `statementsDropOnlyDiscardableResults` checks which results of calls a
// statement can drop.
//
SLANG_UNIT_TEST(statementsDropOnlyDiscardableResults, NoRenderApi)
{
    // A statement can drop the result of a call of a function that states the attribute
    // `[DiscardableResult]`, and of no other function.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "[DiscardableResult] func g() -> Int { return 1; } func f() { g(); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g() -> Int { return 1; } func f() { g(); }",
        "31436");
}

// The test `bitwiseOperatorsTakeIntegers` checks the bitwise operators and their
// compound assignments.
//
SLANG_UNIT_TEST(bitwiseOperatorsTakeIntegers, NoRenderApi)
{
    // The bitwise operators other than the shifts, and their compound assignments, work
    // on two values of one integer type. These checks use `Int` and `UInt`.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int, b: Int) -> Int { return (a & b) | (a ^ b); }",
        "(BlockStmt (Return (Call |<Int> (Call &<Int> (Read a) (Read b)) (Call ^<Int> "
        "(Read a) (Read b)))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int, u: UInt) -> UInt { var r = a; r = ~(r << 2) >> 1; r &= a; r |= a; "
        "r ^= a; r <<= 1; r >>= 1; return (u & 255u) << 3u; }",
        "(BlockStmt (LocalVar r:Int (Read a)) (Write r (Call >><Int, Int> (Call ~<Int> "
        "(Call <<<Int, Int> (Read r) 2)) 1)) (ExprStmt (Call &=<Int> r (Read a))) "
        "(ExprStmt (Call |=<Int> r (Read a))) (ExprStmt (Call ^=<Int> r (Read a))) "
        "(ExprStmt (Call <<=<Int, Int> r 1)) (ExprStmt (Call >>=<Int, Int> r 1)) "
        "(Return (Call <<<UInt, UInt> (Call &<UInt> (Read u) 255) 3)))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Int, u: UInt) -> Int { return a & u; }",
        "39999");

    // A shift and its compound assignment take the number of bits as a value of any
    // integer type, and the value of a shift has the type of its first operand.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int, u: UInt, b: UInt8) -> Int { var r = a << u; r >>= b; return r; }",
        "(BlockStmt (LocalVar r:Int (Call <<<Int, UInt> (Read a) (Read u))) "
        "(ExprStmt (Call >>=<Int, UInt8> r (Read b))) (Return (Read r)))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Float) -> Float { return a & a; }",
        "38021");
}

// The test `operatorsAreGenericInScalarTypes` checks that each operator of the scalar
// types of numbers is one function that takes each of those types that has the
// operator.
//
SLANG_UNIT_TEST(operatorsAreGenericInScalarTypes, NoRenderApi)
{
    // The arithmetic operators other than the remainder and the comparisons take each
    // scalar type of numbers, and the remainder and the bitwise operators take each
    // integer type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int8, b: UInt64, h: Half, d: Double) { let x = a * a; let y = b >> b; "
        "let z = h / h; let w = d < d; let v = -d; }",
        "(BlockStmt (LocalLet x:Int8 (Call *<Int8> (Read a) (Read a))) "
        "(LocalLet y:UInt64 (Call >><UInt64, UInt64> (Read b) (Read b))) "
        "(LocalLet z:Float16 (Call /<Float16> (Read h) (Read h))) "
        "(LocalLet w:Bool (Call <<Float64> (Read d) (Read d))) "
        "(LocalLet v:Float64 (Call -<Float64> (Read d))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(d: Double) -> Double { return d % d; }",
        "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(b: Bool) -> Bool { return b + b; }",
        "39999");

    // A literal among the operands has the type of the other operand, when it can have
    // that type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int8, d: Double) { let x = a + 1; let y = 2 * d; let z = 1.5 - d; }",
        "(BlockStmt (LocalLet x:Int8 (Call +<Int8> (Read a) 1)) "
        "(LocalLet y:Float64 (Call *<Float64> 2 (Read d))) "
        "(LocalLet z:Float64 (Call -<Float64> 1.5 (Read d))))");
    // A literal that cannot have that type leaves the operator without a candidate that
    // takes the types of the operands.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func f(a: Int8) { let x = a + 1000; }",
        "no overload for '+' applicable to arguments of type (Int8, Int)"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func f(a: Int) { let x = a + 1.5; }",
        "no overload for '+' applicable to arguments of type (Int, Float32)"));

    // The type that is expected of a call whose operands are literals decides the type
    // at which the call applies the operator, through each operand that is such a call
    // itself. Without an expected type, the default types of the literals decide.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() { let a: Int64 = 1 + 2 * 3; let b: Half = -1; let c = 1 + 2 * 3; "
        "let d = 1 + 2.5; let e: UInt8 = 200 + 55; }",
        "(BlockStmt (LocalLet a:Int64 (Call +<Int64> 1 (Call *<Int64> 2 3))) "
        "(LocalLet b:Float16 (Call -<Float16> 1)) "
        "(LocalLet c:Int (Call +<Int> 1 (Call *<Int> 2 3))) "
        "(LocalLet d:Float32 (Call +<Float32> 1 2.5)) "
        "(LocalLet e:UInt8 (Call +<UInt8> 200 55)))");

    // An expected type at which the operator does not apply, or that an operand cannot
    // have, decides nothing, and the call has the type of its defaults.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a: Bool = 1 + 2; }", "30019");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a: Int = 1 + 2.5; }", "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { let a: Int8 = 100 + 200; }",
        "30019");

    // Operands of two types share no type at which the operator applies: the checker
    // converts no operand yet.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Int8, b: Int) { let x = a + b; }",
        "39999");

    // The operators `==` and `!=` have a candidate for truth values beside the generic
    // one. The types of the operands rule both out alike, so operands of two types are
    // reported as operands that the operator does not take, and not as operands that
    // should be truth values.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func f(u: UInt, i: Int) -> Bool { return u == i; }",
        "no overload for '==' applicable to arguments of type (UInt, Int)"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "struct S {} func f(s: S) -> Bool { return s != s; }",
        "no overload for '!=' applicable to arguments of type (S, S)"));

    // The checker keeps what each check of a call that waits for its type gives, so the
    // work of checking a sum does not double with each of its operands.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> Float { let x: Float = 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 + 1 "
        "+ 1 + 1 + 1 + 1 + 1 + 1; return x; }",
        "");

    // Only a declaration of the core module conforms to an interface of the scalar
    // types.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S : __BuiltinArithmeticType {}",
        "30830");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S {} extension S : __BuiltinIntegerType {}",
        "30830");

    // An interface of another module cannot have such an interface as a base, through
    // which any type could conform to it. An associated type can require it, because a
    // requirement makes no type conform.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I : __BuiltinIntegerType {} struct S : I {} "
        "func f(s: S) -> S { return s & s; }",
        "30830");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A : __BuiltinIntegerType; }",
        "");
}

// The test `literalsStateTypesWithSuffixes` checks the suffixes of numeric literals.
//
SLANG_UNIT_TEST(literalsStateTypesWithSuffixes, NoRenderApi)
{
    // An integer literal with the suffix `u` is a `UInt` when that type holds its
    // integer, and a floating-point literal with the suffix `f` is a `Float32`, with a
    // letter of either case.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(x: Int) { let a = 1u; let b = 0x10U; let c = 1.5f; let d = 2.0F; "
        "let e : UInt = 4294967295u; }",
        "(BlockStmt (LocalLet a:UInt 1) (LocalLet b:UInt 16) (LocalLet c:Float32 1.5) "
        "(LocalLet d:Float32 2) (LocalLet e:UInt 4294967295))");

    // The suffixes `ll` and `z` state a width, alone or beside the suffix `u`, and the
    // suffix `l` states the width that a literal has without it. The suffixes `h` and
    // `lf` state the types `Float16` and `Float64`.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() { let a = 1ll; let b = 1ull; let c = 1LLU; let d = 1z; let e = 1uz; "
        "let g = 1l; let h = 1ul; }",
        "(BlockStmt (LocalLet a:Int64 1) (LocalLet b:UInt64 1) (LocalLet c:UInt64 1) "
        "(LocalLet d:IntPtr 1) (LocalLet e:UIntPtr 1) (LocalLet g:Int 1) (LocalLet h:UInt 1))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() { let a = 1.5h; let b = 1.5hf; let c = 1.5lf; let d = 1.5L; }",
        "(BlockStmt (LocalLet a:Float16 1.5) (LocalLet b:Float16 1.5) (LocalLet c:Float64 1.5) "
        "(LocalLet d:Float64 1.5))");

    // The two letters of such a suffix stand in either order.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() { let a = 1.5fh; let b = 1.5fl; }",
        "(BlockStmt (LocalLet a:Float16 1.5) (LocalLet b:Float64 1.5))");

    // Each suffix, and the lack of one, allows a list of types, and a literal has the
    // first of them that holds its integer. A literal that is not decimal can be a
    // `UInt` before it is an integer of 64 bits.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() { let a = 2147483648; let b = 4294967296u; let c = 0x80000000; "
        "let d = 0x100000000; }",
        "(BlockStmt (LocalLet a:Int64 2147483648) (LocalLet b:UInt64 4294967296) "
        "(LocalLet c:UInt 2147483648) (LocalLet d:Int64 4294967296))");

    // A literal with a suffix has the type that the suffix states, whatever type is
    // expected of it.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a : Float = 1u; }", "30019");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a : Double = 1.5f; }", "30019");

    // A literal without a suffix has the type that is expected of it, when that type is
    // an integer type that holds its integer, or a floating-point type. A
    // floating-point literal is a value of no integer type. The names `int32_t` and
    // `uint32_t` are aliases of `Int32` and `UInt32`, which are types of their own
    // beside `Int` and `UInt`.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() { let a : Int8 = 127; let b : UInt8 = 255; let c : Int64 = 1; "
        "let d : Half = 1; let e : Double = 2.5; let g : uint32_t = 3; let h : int32_t = 3; "
        "let i : uint16_t = 65535; let j : UIntPtr = 4294967295; }",
        "(BlockStmt (LocalLet a:Int8 127) (LocalLet b:UInt8 255) (LocalLet c:Int64 1) "
        "(LocalLet d:Float16 1) (LocalLet e:Float64 2.5) (LocalLet g:UInt32 3) "
        "(LocalLet h:Int32 3) (LocalLet i:UInt16 65535) (LocalLet j:UIntPtr 4294967295))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a : Int8 = 128; }", "30019");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a : UInt8 = 256; }", "30019");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a : Int = 1.5; }", "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { let a : Int = 2147483648; }",
        "30019");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a : Bool = 1; }", "30019");

    // The checker reports a literal whose suffix is no suffix of the language.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a = 1uu; }", "39999");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a = 1lll; }", "39999");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a = 1lz; }", "39999");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a = 1i32; }", "39999");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a = 0x1Fq; }", "39999");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a = 1.5ff; }", "39999");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a = 1.5hl; }", "39999");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a = 1.5q; }", "39999");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a = 1e5x; }", "39999");

    // It reports an integer literal that is too large for every type that its suffix
    // allows.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a = 4294967296z; }", "31446");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { let a = 18446744073709551616; }",
        "31446");

    // The checker does not read a hexadecimal floating-point literal yet.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a = 0x1.8p3; }", "31431");
}

// The test `vectorsAreCreatedAndCombined` checks a call whose callee is a vector type,
// and the operators of vectors.
//
SLANG_UNIT_TEST(vectorsAreCreatedAndCombined, NoRenderApi)
{
    // The arguments of a call of a vector type state the elements in order: a value of
    // the element type states one element, and a vector of such elements states its
    // elements. One value of the element type states every element. A literal takes the
    // element type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(v: float3, s: Float) { let a = float3(1.0, 2.0, 3.0); let b = float3(s); "
        "let c = float4(v, 1.0); let d = float4(v.xy, v.zz); let e = float3(1, 2, 3); "
        "let g = int2(1, 2); }",
        "(BlockStmt (LocalLet a:Vector<Float32, 3> (MakeVector 1 2 3)) "
        "(LocalLet b:Vector<Float32, 3> (MakeVectorFromScalar (Read s))) "
        "(LocalLet c:Vector<Float32, 4> (MakeVector (Read v) 1)) "
        "(LocalLet d:Vector<Float32, 4> (MakeVector (Swizzle (Read v) 0 1) (Swizzle (Read v) 2 "
        "2))) "
        "(LocalLet e:Vector<Float32, 3> (MakeVector 1 2 3)) "
        "(LocalLet g:Vector<Int, 2> (MakeVector 1 2)))");

    // Arguments that state another number of elements than the vector has are a call
    // that the vector type does not take.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { let a = float3(1.0, 2.0); }",
        "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(v: float4) { let a = float3(v); }",
        "39999");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a = float3(); }", "39999");

    // A vector of one element is a vector like any other: it keeps its type, it states
    // its one element in order, and it does not state the value of every element. A
    // call of a vector type with a vector of that type is an explicit coercion.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "typealias float1 = Vector<Float, 1>; "
        "func f(v: float1) { let a = float3(v, 1.0, 2.0); let b = float1(v); }",
        "(BlockStmt (LocalLet a:Vector<Float32, 3> (MakeVector (Read v) 1 2)) "
        "(LocalLet b:Vector<Float32, 1> (Read v)))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "typealias float1 = Vector<Float, 1>; func f(v: float1) { let a = float3(v); }",
        "39999");

    // An argument that is no vector of the element type has to have the element type.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let a = float2(true); }", "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(i: int2) { let a = float2(i); }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(x: Int) { let a = float3(1.0, 2.0, x); }",
        "30019");

    // An operator works on two vectors with one element type and one element count, or
    // on a vector and a value of the type of its elements. A comparison gives a vector
    // of truth values.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: float3, b: float3) { let c = a + b * a - a / 2.0; let d = 2.0 * c; "
        "let e = -c; var m = a; m += b; m *= 2.0; let lt = a < b; let eq = a == b; }",
        "(BlockStmt (LocalLet c:Vector<Float32, 3> (Call -<Float32, 3> (Call "
        "+<Float32, 3> (Read a) (Call *<Float32, 3> (Read b) (Read a))) (Call "
        "/<Float32, 3> (Read a) 2))) (LocalLet d:Vector<Float32, 3> (Call *<Float32, "
        "3> 2 (Read c))) (LocalLet e:Vector<Float32, 3> (Call -<Float32, 3> (Read "
        "c))) (LocalVar m:Vector<Float32, 3> (Read a)) (ExprStmt (Call +=<Float32, 3> "
        "m (Read b))) (ExprStmt (Call *=<Float32, 3> m 2)) (LocalLet lt:Vector<Bool, "
        "3> (Call <<Float32, 3> (Read a) (Read b))) (LocalLet eq:Vector<Bool, 3> "
        "(Call ==<Float32, 3> (Read a) (Read b))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(i: int2, u: uint2) { let a = i % 2; let b = u + u; let c = i * int2(1, 2); }",
        "(BlockStmt (LocalLet a:Vector<Int, 2> (Call %<Int, 2> (Read i) 2)) (LocalLet "
        "b:Vector<UInt, 2> (Call +<UInt, 2> (Read u) (Read u))) (LocalLet "
        "c:Vector<Int, 2> (Call *<Int, 2> (Read i) (MakeVector 1 2))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: float3, i: int2) { let c = a + i; }",
        "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: float3, b: float2) { let c = a + b; }",
        "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: bool2, b: bool2) { let c = a + b; }",
        "39999");
}

// The test `tuplesAmongArgumentsTakeElementTypesOfParameters` checks that an argument
// of a call that is a tuple takes the element types of a parameter of a tuple type, and
// that the checker infers generic arguments from the elements of such a tuple.
//
SLANG_UNIT_TEST(tuplesAmongArgumentsTakeElementTypesOfParameters, NoRenderApi)
{
    // Each element of the tuple is checked against the element type at its position, so
    // an integer literal takes the type `Float` where that is the element type, also in
    // a tuple that is an element of the argument.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(x: (Int, Float)) {} func f() { g((1, 2)); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(x: ((Int, Float), Float)) {} func f() { g(((1, 2), 3)); }",
        "");

    // A tuple with an element that cannot be passed as a value of its element type, or
    // with another number of elements than the tuple type, cannot be passed. The call
    // reports the element, or the tuple, as a value of another type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(x: (Int, Bool)) {} func f() { g((1, 2)); }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(x: (Int, Float)) {} func f() { g((1, 2, 3)); }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(x: Int) {} func f() { g((1, 2)); }",
        "30019");

    // The elements of the tuple choose among the functions of a name as whole arguments
    // do.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g(x: (Int, Bool)) -> Bool { return true; } "
        "func g(x: (Int, Float)) -> Float { return 1.0; } "
        "func f() { let a = g((1, 2)); let b = g((1, true)); }",
        "(BlockStmt (LocalLet a:Float32 (Call g (MakeTuple 1 2))) "
        "(LocalLet b:Bool (Call g (MakeTuple 1 true))))");

    // An element of the tuple gives a generic parameter a generic argument as a whole
    // argument does: a value by its type, and a literal by its default type where the
    // element type is the generic parameter alone.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g<T>(x: (T, Float)) -> T { return g(x); } "
        "func f(b: Bool) { let a = g((1, 2)); let c = g((b, 2)); }",
        "(BlockStmt (LocalLet a:Int (Call g<Int> (MakeTuple 1 2))) "
        "(LocalLet c:Bool (Call g<Bool> (MakeTuple (Read b) 2))))");

    // A tuple that is passed to a generic parameter alone has the tuple type of the
    // default types of its elements.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g<T>(x: T) -> T { return x; } func f() { let a = g((1, 2.5)); }",
        "(BlockStmt (LocalLet a:(Int, Float32) (Call g<(Int, Float32)> (MakeTuple 1 2.5))))");

    // A tuple of types is no proper value, so no parameter takes it, and each element
    // that is a type gets a report.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(x: (Int, Float)) {} func f() { g((Int, Float)); }",
        "31435 31435");
}

// The test `subscriptsAfterTypesNameArrayTypes` checks the array types that a
// subscript term whose base is a type denotes.
//
SLANG_UNIT_TEST(subscriptsAfterTypesNameArrayTypes, NoRenderApi)
{
    // The type `T[N]` is the struct `Array` of the core module at the generic
    // arguments `T` and `N`, whichever way the source text writes it.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "@Global var a: Int[3]; @Global var b: Array<Int, 3>;",
        "(GlobalVar name:a Signature:{Array<Int, 3>}) (GlobalVar name:b Signature:{Array<Int, "
        "3>})");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Int[3]) -> Array<Int, 3> { return a; }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Int[3]) -> Int[4] { return a; }",
        "30019");

    // The element type can be an array type, whose element count the source text
    // states first, and the element count can be a generic value parameter.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "@Global var m: Float[2][3];",
        "(GlobalVar name:m Signature:{Array<Array<Float32, 2>, 3>})");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<T, let N: Int> { var items: T[N]; }",
        "");

    // The element type is a proper type, and the element count is a compile-time
    // value of the type `Int`.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "interface I {} @Global var g: I[3];", "30060");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: Int[Int];", "31435");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: Int[1.5];", "30019");

    // An element count between parentheses is the element count itself, and an element
    // count of zero is allowed. An element count can be any compile-time value, and
    // these checks cover the result of arithmetic: the constant that a call of an
    // arithmetic operator computes from constants, and a stuck call where an argument
    // is a generic value parameter.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "@Global var a: Int[(3)]; @Global var b: Int[0]; @Global var c: Int[1 + 2];",
        "(GlobalVar name:a Signature:{Array<Int, 3>}) (GlobalVar name:b Signature:{Array<Int, "
        "0>}) (GlobalVar name:c Signature:{Array<Int, 3>})");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct S<let N: Int> { var a: Int[N * 2]; }",
        "(Generic name:S parameters:[(GenericValueParam name:N Signature:{Int})] "
        "inner:(Struct members:[(Field name:a Signature:{Array<Int, N * 2>})]))");

    // The checker reports an expression for an element count that divides by zero.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: Int[1 / 0];", "30002");

    // The checker gives the generic arguments of `Array` no rule of their own, so it
    // does not report an element count that is negative.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "@Global var g: Int[-1];",
        "(GlobalVar name:g Signature:{Array<Int, -1>})");

    // An array type states one element count. The checker does not handle the array
    // type that states none yet.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: Int[2, 3];", "30900");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S {} @Global var g: S[];", "31431");

    // An array type whose element type has an error gets no report about its element
    // count.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: Undefined[];", "30015");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: Undefined[2, 3];", "30015");

    // A subscript term whose base has an error does not say whether it is an array
    // type, so the checker judges nothing about what stands between its brackets. It
    // still reports a mistake that it finds in one of those terms by itself.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: Undefined[-1];", "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "@Global var g: Undefined[undefined % 2];",
        "30015 30015");
}

// The test `signatureReportsVariablesWithoutType` checks the variables that state no
// type.
//
SLANG_UNIT_TEST(signatureReportsVariablesWithoutType, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g;", "31433");

    // Validation reports a field without a type, and the checker adds nothing.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S { var x; }", "31418");
}

//
// # Expressions
//

// The test `expressionsReadPlacesAndCallFunctions` checks the expressions that name a
// variable or an enum case, read a field, make a tuple, and call a function or a
// constructor.
//
SLANG_UNIT_TEST(expressionsReadPlacesAndCallFunctions, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int) -> Int { return a; }",
        "(BlockStmt (Return (Read a)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g(a: Int) -> Int { return a; } func f(a: Int) -> Int { return g(g(a)); }",
        "(BlockStmt (Return (Call g (Call g (Read a)))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct S { var x: Int; } func f(s: S) -> Int { return s.x; }",
        "(BlockStmt (Return (Read (Member s x))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int, b: Bool) -> (Int, Bool) { return (a, b); }",
        "(BlockStmt (Return (MakeTuple (Read a) (Read b))))");

    // A call of a type is a call of a constructor of the type, and the body of a
    // constructor reaches the fields of the instance that it fills in.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct S { var x: Int; init(v: Int) { x = v; this.x = v; } } "
        "func f() -> S { return S(1); }",
        "(BlockStmt (Return (Call S.<Constructor> 1)))");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct S { var x: Int; init(v: Int) { x = v; } }",
        "(Struct name:S members:[(Field name:x Signature:{Int}) (Constructor Signature:{(Int) -> "
        "S} "
        "Body:{(BlockStmt (Write (Member (ThisExpr) x) (Read v)))} "
        "parameters:[(Param name:v Signature:{Int})])])");

    // A parameter that the callee writes to takes the place itself.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g(a: inout Int) {} func f() { var x = 1; g(x); }",
        "(BlockStmt (LocalVar x:Int 1) (ExprStmt (Call g x)))");

    // An enum case is a value of its enum, which a member term on the enum names, as
    // `E.a` does.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "enum E { a, b } func f(c: Bool) -> E { let e = E.a; return c ? e : E.b; }",
        "(BlockStmt (LocalLet e:E E.a) (Return (Conditional (Read c) (Read e) E.b)))");
}

// The test `conditionalsChooseBetweenTwoValues` checks conditionals, and the operators
// `&&` and `||`, which are conditionals: the nodes that they give, the rule that
// decides the type of a conditional, and the types that the parts must have.
//
SLANG_UNIT_TEST(conditionalsChooseBetweenTwoValues, NoRenderApi)
{
    // A conditional computes its condition and then one of its two values, and `&&` and
    // `||` are conditionals in which a constant is one of the values.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(c: Bool, a: Int) -> Int { return c ? a : 1; }",
        "(BlockStmt (Return (Conditional (Read c) (Read a) 1)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Bool, b: Bool) -> Bool { return a && b || !a; }",
        "(BlockStmt (Return (Conditional (Conditional (Read a) (Read b) false) true "
        "(Call ! (Read a)))))");

    // The first value decides the type of a conditional, unless only the second value
    // has a fixed type, as the variable `a` has here and the literal `1` has not. The
    // first of two literals decides with its default type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(c: Bool, a: Float) { let x = c ? 1 : a; let y = c ? 1 : 2; }",
        "(BlockStmt (LocalLet x:Float32 (Conditional (Read c) 1 (Read a))) "
        "(LocalLet y:Int (Conditional (Read c) 1 2)))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(c: Bool) { let x = c ? 1 : 2.5; }",
        "30019");

    // A value of another type than the type of the conditional is one mistake, and
    // gives one diagnostic: the code around the conditional does not report the
    // conditional again, although it expects the type of that value.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(c: Bool, x: Int, y: Float) -> Float { return c ? x : y; }",
        "30019");

    // The condition is a `Bool`, and so is each operand of `&&` and of `||`.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(c: Int) -> Int { return c ? 1 : 2; }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Bool, b: Int) -> Bool { return a && b; }",
        "30019");
}

// The test `compoundAssignmentsCallFunctions` checks that a compound assignment is a
// call of a function that takes its first operand as a place.
//
SLANG_UNIT_TEST(compoundAssignmentsCallFunctions, NoRenderApi)
{
    // A compound assignment is a call of the functions with the name of its operator,
    // which take the first operand as a place that they change. A module can declare
    // such a function for a type that it declares.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() { var x = 1; x += 2; var y = 1.5; y *= 2; }",
        "(BlockStmt (LocalVar x:Int 1) (ExprStmt (Call +=<Int> x 2)) (LocalVar "
        "y:Float32 1.5) (ExprStmt (Call *=<Float32> y 2)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct S { var v: Int; } func +=(a: inout S, b: Int) { a.v += b; } "
        "func f(s: inout S) { s += 1; }",
        "(BlockStmt (ExprStmt (Call += s 1)))");

    // The first operand of a compound assignment is a place that allows modifying,
    // which a `let` variable is not.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let x = 1; x += 2; }", "30047");
}

// The test `callsPassInstances` checks that a call of a function that is called on an
// instance passes the instance before its arguments: as a value to a function that
// reads the instance, and as a place to a function that states `[mutating]`.
//
SLANG_UNIT_TEST(callsPassInstances, NoRenderApi)
{
    // The instance is the value of the base of a member term, or the instance of the
    // body when the call names the function alone.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct S { var x: Int; func get(d: Int) -> Int { return x + d; } } "
        "func f(s: S) -> Int { return s.get(1); }",
        "(BlockStmt (Return (Call S.get (Read s) 1)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct S { var x: Int; init(v: Int) { x = v; } func twice() -> Int { return x + x; } } "
        "func f() -> Int { return S(2).twice(); }",
        "(BlockStmt (Return (Call S.twice (Call S.<Constructor> 2))))");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct S { func a() -> Int { return 1; } func b() -> Int { return a(); } }",
        "(Struct name:S members:[(Func name:a Signature:{(S) -> Int} Body:{(BlockStmt (Return "
        "1))}) (Func name:b Signature:{(S) -> Int} Body:{(BlockStmt (Return (Call S.a (Read "
        "(ThisExpr)))))})])");

    // A function that states `[mutating]` takes the place of its instance. Its body can
    // write a field of the instance, and can call another such function on the
    // instance.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct S { var x: Int; [mutating] func bump() { x = x + 1; } "
        "[mutating] func twice() { bump(); this.bump(); } }",
        "(Struct name:S members:[(Field name:x Signature:{Int}) (Func name:bump "
        "Signature:{(inout S) -> ()} Body:{(BlockStmt (Write (Member (ThisExpr) x) "
        "(Call +<Int> (Read (Member (ThisExpr) x)) 1)))}) (Func name:twice "
        "Signature:{(inout S) -> ()} Body:{(BlockStmt (ExprStmt (Call S.bump "
        "(ThisExpr))) (ExprStmt (Call S.bump (ThisExpr))))})])");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct S { var x: Int; [mutating] func bump() { x = x + 1; } } struct P { var s: S; } "
        "func f(a: inout P) { var l = a.s; l.bump(); a.s.bump(); }",
        "(BlockStmt (LocalVar l:S (Read (Member a s))) (ExprStmt (Call S.bump l)) "
        "(ExprStmt (Call S.bump (Member a s))))");

    // The call chooses its callee before it passes the instance, so one name can have a
    // function that changes its instance and one that reads it.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct S { var x: Int; [mutating] func set(v: Int) { x = v; } "
        "func set(b: Bool) {} } "
        "func f(a: inout S, c: S) { a.set(1); c.set(true); }",
        "(BlockStmt (ExprStmt (Call S.set a 1)) (ExprStmt (Call S.set (Read c) true)))");

    // The instance of a call of a function that states `[mutating]` is a place that the
    // code can change. The instance of a function that does not state the attribute, a
    // parameter of the mode `in`, a `let` variable and the result of a call are none.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var x: Int; [mutating] func bump() { x = x + 1; } func g() { bump(); } }",
        "30050");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var x: Int; [mutating] func bump() { x = x + 1; } } "
        "func f(a: S) { a.bump(); }",
        "30050");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var x: Int; [mutating] func bump() { x = x + 1; } } "
        "func f(a: S) { let b = a; b.bump(); }",
        "30050");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var x: Int; [mutating] func bump() { x = x + 1; } } "
        "func g() -> S { var s: S; return s; } func f() { g().bump(); }",
        "30050");

    // A field that the keyword `let` declares allows reading alone in the body of a
    // function that states `[mutating]`, as it does in any body but that of a
    // constructor.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { let x: Int; [mutating] func set() { x = 1; } }",
        "30011");

    // The attribute says nothing about a function that is called on no instance.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "[mutating] func f() {}",
        "(Func name:f Signature:{() -> ()} Body:{(BlockStmt)})");
}

// The test `expressionsChooseAmongOverloads` checks how a call chooses its callee, and
// how a literal and a call of an operator on literals take the type that is expected
// of them.
//
// The dump of a body writes the name of a callee and not its signature, so a case
// shows which overload a call took by the type of a local variable that the call
// gives its value.
//
SLANG_UNIT_TEST(expressionsChooseAmongOverloads, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int, b: Float) -> Float { let x = a + 1; return b * 2; }",
        "(BlockStmt (LocalLet x:Int (Call +<Int> (Read a) 1)) (Return (Call "
        "*<Float32> (Read b) 2)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() { let x = 1 + 2; let y: Float = 1 + 2; let z = 1 + 2.5; }",
        "(BlockStmt (LocalLet x:Int (Call +<Int> 1 2)) (LocalLet y:Float32 (Call "
        "+<Float32> 1 2)) (LocalLet z:Float32 (Call +<Float32> 1 2.5)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int) -> Bool { return -a < 1 + 2 * 3; }",
        "(BlockStmt (Return (Call <<Int> (Call -<Int> (Read a)) (Call +<Int> 1 (Call "
        "*<Int> 2 3)))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g(a: Int) -> Int { return a; } func g(a: Bool) -> Bool { return a; } "
        "func f() -> Bool { return g(true); }",
        "(BlockStmt (Return (Call g true)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g(a: Int) -> Int { return a; } func g(a: Float) -> Bool { return true; } "
        "func f() { let x = g(1); let y = g(1.5); }",
        "(BlockStmt (LocalLet x:Int (Call g 1)) (LocalLet y:Bool (Call g 1.5)))");

    // A call chooses in the same way among the functions that are called on an
    // instance, and the instance does not help to choose.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct S { func g(a: Int) -> Int { return a; } func g(a: Float) -> Float { return a; } } "
        "func f(s: S) { let x: Float = s.g(1); let y = s.g(1); }",
        "(BlockStmt (LocalLet x:Float32 (Call S.g (Read s) 1)) "
        "(LocalLet y:Int (Call S.g (Read s) 1)))");

    // An infix operator takes the functions without a fixity modifier, so the prefix
    // `-` of the core module is no candidate for `a - b`.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S {} prefix func -(a: S) -> S { return a; } "
        "func f(a: S, b: S) -> S { return a - b; }",
        "39999");

    // No function takes an `Int` and a `Float`, a numeric literal is no `Bool`, a
    // floating-point literal is no `Int`, and a call has no more arguments than its
    // callee has parameters.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Int, b: Float) { let x = a + b; }",
        "39999");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let x: Bool = 1; }", "30019");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Int { return 1.5; }", "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: Int) {} func f() { g(1, 2); }",
        "39999");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func f(a: Int, b: Float) { let x = a + b; }",
        "no overload for '+' applicable to arguments of type (Int, Float32)"));
}

// The test `callsWithoutApplicableCandidateReportClosestOne` checks what a call reports
// when none of its candidates is applicable: what it reports as a call of the one
// candidate that is closest to being applicable, or that no candidate is applicable
// when several are equally close.
//
SLANG_UNIT_TEST(callsWithoutApplicableCandidateReportClosestOne, NoRenderApi)
{
    // A call of one function reports what is wrong with it as a call of that function:
    // the number of its arguments, an argument of another type, an argument that is no
    // place, or generic arguments that its arguments do not imply.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func g(a: Int, b: Int) {} func f() { g(1); }",
        "not enough arguments to call (got 1, expected 2)"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func g(a: Int, b: Int = 0) {} func f() { g(1, 2, 3); }",
        "too many arguments to call (got 3, expected 2)"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func g(a: Int, b: Int = 0) {} func f() { g(); }",
        "not enough arguments to call (got 0, expected 1)"));
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: Int, b: Int) {} func f() { g(true, 1); }",
        "30019");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func g(a: inout Int) {} func f() { g(1); }",
        "argument passed to parameter 'a' must be l-value"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func g<T>(a: Int) {} func f() { g(1); }",
        "could not specialize generic for arguments of type (Int)"));

    // Each argument that its parameter does not take gets a report.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: Int, b: Int) {} func f() { g(true, 1.5); }",
        "30019 30019");

    // A candidate that takes the number of arguments of the call is closer to being
    // applicable than one that does not, so a call whose other candidates take another
    // number of arguments reports what a call of that one candidate reports.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: Int) {} func g(a: Int, b: Int) {} func g(a: Int, b: Int, c: Int) {} "
        "func f() { g(true, 1); }",
        "30019");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func g(a: Int) {} func g(a: inout Int, b: Int) {} func f() { g(1, 2); }",
        "argument passed to parameter 'a' must be l-value"));

    // A candidate whose parameters take the types of the arguments is closer than one
    // that those types rule out, so the call reports the argument that is no place for
    // the first, whether or not that candidate is generic.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func g(a: inout Int) {} func g(a: Bool) {} func f() { g(1); }",
        "argument passed to parameter 'a' must be l-value"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func g<T>(a: inout T) {} func g(a: Bool) {} func f() { g(1); }",
        "argument passed to parameter 'a' must be l-value"));

    // A generic candidate whose generic arguments the call does not imply and a
    // candidate with a parameter that does not take the type of its argument fail at
    // the same step, so neither is closer.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func g<T>(a: Int) {} func g(a: Bool) {} func f() { g(1); }",
        "no overload for 'g' applicable to arguments of type (Int)"));

    // A call that waits for the type that is expected of it reports a mistake of its
    // own itself, also where it is an argument of a call with several candidates.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T>(a: T) throws Int -> T { return a; } func h(a: Int) {} func h(a: Float) {} "
        "func f() { h(g(1)); }",
        "30094");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func id<T>(a: T) -> T { return a; } func h(a: Int) {} func h(a: Float) {} "
        "func f() { h(try id(1)); }",
        "30091");

    // Several candidates that fail at the same step are equally close, and the call
    // reports that no candidate is applicable.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func g(a: Int) {} func g(a: UInt) {} func f() { g(true); }",
        "no overload for 'g' applicable to arguments of type (Bool)"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func g(a: Int) {} func g(a: Int, b: Int) {} func f() { g(); }",
        "no overload for 'g' applicable to arguments of type ()"));
}

// The test `expressionsReportMisuse` checks the expressions that the checker reports:
// a term that is no value where one is needed, a use of an instance where there is
// none, a name that no member has, and a call of a function on an instance where the
// call gives no instance of the type that the function takes. It also checks that one
// mistake gives one diagnostic.
//
SLANG_UNIT_TEST(expressionsReportMisuse, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let x = Missing; }", "30015");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let x = Int; }", "31435");

    // A type with an error, which a diagnostic has reported, does not say what converts
    // to it, so a term that is checked against it gets no report of its own, wherever
    // the term stands. The checks cover the initial value of a variable, an argument of
    // a call, the value of a `return`, and the value of an assignment.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let x: Nope = Int; }", "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: Nope) {} func f() { g(Int); }",
        "30015");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Nope { return Int; }", "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var x: Nope; } func f(s: inout S) { s.x = Int; }",
        "30015");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: Nope = Int;", "30015");

    // A function takes no type as an argument, and the report says that the argument is
    // no value.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: Int) {} func f() { g(Int); }",
        "31435");

    // A tuple with an element that denotes no value gets a report for each such
    // element, and as the target of an assignment it gets no further report.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { (Int, Float) = 1; }",
        "31435 31435");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let x = this; }", "31434");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var x: Int; static func f() -> Int { return x; } }",
        "31434");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var x: Int; } func f(s: S) { let y = s.z; }",
        "30027");

    // A function that is called on an instance needs an instance of its type. A call
    // that names the function through its type gives none, and neither does a call by
    // the name alone in a `static` function. The body of a member of a nested type has
    // an instance of another type. A `static` function needs none.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { func a() -> Int { return 1; } } func f() -> Int { return S.a(); }",
        "31434");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { func a() -> Int { return 1; } static func b() -> Int { return a(); } }",
        "31434");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { func a() -> Int { return 1; } "
        "struct T { func b() -> Int { return a(); } } }",
        "31434");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { static func a() -> Int { return 1; } func b() -> Int { return a(); } } "
        "func f() -> Int { return S.a(); }",
        "");

    // One mistake gives one diagnostic, however many terms hold it: a call with
    // several applicable candidates, a tuple, and a member access report nothing more
    // about a part that has been reported.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: Int) -> Int { return a; } func f() -> Int { return g(Missing + 1) * 2; }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { let x: (Int, Int) = (Missing, 1); }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { let x = (Missing, 1).a; }",
        "30015");

    // Two members with one name that are not both overloadable leave the name
    // ambiguous. Validation reports the second declaration as well.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "struct S { static var a: Int = 1; static var a: Int = 2; } "
        "func f() -> Int { return S.a; }",
        "ambiguous reference to 'a'"));
}

// The test `expressionsReportWhatIsNotSupported` checks that the checker reports each
// form of expression that it does not handle yet as not supported, and does not take
// it for something else.
//
SLANG_UNIT_TEST(expressionsReportWhatIsNotSupported, NoRenderApi)
{
    // A value that the checker builds no expression for
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { property p: Int { get { return 1; } } } func f(s: S) { let x = s.p; }",
        "31431");

    // Calls that need an inference that the checker lacks: of a function with a
    // `where` clause whose proposition is no conformance, and of one that leaves a
    // generic parameter to its default value
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T>(a: T) -> T where T == Int { return a; } func f() -> Int { return g(1); }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T = Int>(a: Int) -> Int { return a; } func f() -> Int { return g(1); }",
        "31431");

    // A function with a `where` clause that the checker does not read, whose number
    // of parameters does not fit the call, is not applicable at any generic
    // arguments, so the checker infers nothing for it, and reports nothing.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g<T>(a: T) where T == Int {} "
        "func g(a: Int, b: Int) -> Int { return a; } "
        "func f() -> Int { return g(1, 2); }",
        "(BlockStmt (Return (Call g 1 2)))");

    // A `static` function that a call names through an instance, and with it the
    // functions of the same name that are called on an instance
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { static func a() -> Int { return 1; } } "
        "func f(s: S) -> Int { return s.a(); }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { func a(v: Int) -> Int { return v; } static func a(v: Float) -> Float { "
        "return v; } } func f(s: S) -> Int { return s.a(1); }",
        "31431");
}

// The test `callsPassDefaultValues` checks that a call can leave out the arguments of
// the last parameters of its callee when each of them has a default value, and that
// the call then passes the default value of each.
//
SLANG_UNIT_TEST(callsPassDefaultValues, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g(a: Int, b: Int = 2, c: Int = 3) -> Int { return a; } "
        "func f() -> Int { return g(1) + g(1, 5) + g(1, 5, 6); }",
        "(BlockStmt (Return (Call +<Int> (Call +<Int> (Call g 1 (DefaultValue b:Int) "
        "(DefaultValue c:Int)) (Call g 1 5 (DefaultValue c:Int))) (Call g 1 5 6))))");

    // A constructor and a function that is called on an instance take default values
    // as any function does.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct S { var x: Int; init(start: Int = 7) { x = start; } "
        "func plus(n: Int = 1) -> Int { return x + n; } } "
        "func f() -> Int { return S().plus(); }",
        "(BlockStmt (Return (Call S.plus (Call S.<Constructor> (DefaultValue start:Int)) "
        "(DefaultValue n:Int))))");

    // A parameter for which the call passes a default value does not help to choose
    // among the candidates: the types of the arguments that the call states do. No
    // type is expected of the call here, so the default type of the argument chooses,
    // and the type of `x` shows which candidate the call took.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g(a: Int, b: Float = 0) -> Float { return b; } "
        "func g(a: Float, b: Int = 0) -> Int { return b; } "
        "func f() { let x = g(1); }",
        "(BlockStmt (LocalLet x:Float32 (Call g 1 (DefaultValue b:Float32))))");

    // Two candidates that take the stated arguments with the same types leave the
    // call ambiguous. The ID is also that of a call that no candidate takes, so the
    // check reads the message.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func g(a: Int) -> Int { return a; } func g(a: Int, b: Int = 0) -> Int { return a; } "
        "func f() -> Int { return g(1); }",
        "ambiguous call to 'g'"));

    // A parameter takes an argument that is a call with several candidates when its
    // type chooses one of them. An argument whose candidates the type does not decide
    // gives one report, which says that the argument is ambiguous.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func k(a: Int) -> Int { return a; } func k(a: UInt) -> UInt { return a; } "
        "func m(a: UInt) {} func f() { m(k(1)); }",
        "");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func h(a: Int, b: UInt) -> Int { return a; } "
        "func h(a: UInt, b: Int) -> Int { return b; } "
        "func g(a: Int) {} func f() { g(h(1, 1)); }",
        "ambiguous call to 'h' with arguments of type (Int, Int)"));
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func h(a: Int, b: UInt) -> Int { return a; } "
        "func h(a: UInt, b: Int) -> Int { return b; } "
        "func g(a: Int) {} func f() { g(h(1, 1)); }",
        "39999");

    // A call cannot leave out the argument of a parameter without a default value, or
    // of a parameter that takes a place.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: Int, b: Int = 0) -> Int { return a; } func f() -> Int { return g(); }",
        "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: Int, b: out Int = 1) {} func f() { g(1); }",
        "39999");

    // A default value that needs itself is a cycle.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: Int = g()) -> Int { return a; }",
        "31430");

    // A function can call itself with its own default value: the body needs the
    // default value, and the default value does not need the body.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: Int = 1) -> Int { return g(); }",
        "");
}

// The test `statementsCheckSwitch` checks `switch` statements: the nodes that they
// give, what a `break` and a `continue` in a case name, and what the checker requires
// of the subject and of the labels.
//
SLANG_UNIT_TEST(statementsCheckSwitch, NoRenderApi)
{
    // A `Switch` holds its subject and a `SwitchCase` for each case. A `SwitchCase`
    // holds the values of the `case` labels and then the block of the statements. The
    // node of the case that has the `default` label holds no values, even when `case`
    // labels stand beside `default`.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(n: Int) -> Int { switch (n) { case 0: return 1; case 1: case 2: let x = 2; "
        "return x; default: break; } return 0; }",
        "(BlockStmt (Switch (Read n) (SwitchCase 0 (BlockStmt (Return 1))) (SwitchCase 1 2 "
        "(BlockStmt (LocalLet x:Int 2) (Return (Read x)))) (SwitchCase (BlockStmt (Break)))) "
        "(Return 0))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(n: Int) { switch (n) { case 0: break; case 1: default: break; } switch (n) {} }",
        "(BlockStmt (Switch (Read n) (SwitchCase 0 (BlockStmt (Break))) (SwitchCase (BlockStmt "
        "(Break)))) (Switch (Read n)))");

    // The subject can be a value of an enum, and a case then states cases of the enum.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "enum E { a, b } func f(e: E) { switch (e) { case E.a: break; case E.b: break; } }",
        "(BlockStmt (Switch (Read e) (SwitchCase E.a (BlockStmt (Break))) (SwitchCase E.b "
        "(BlockStmt (Break)))))");

    // The parser reports a `case` label that states nothing, and statements that stand
    // before the first label, and the checker adds no report. The case of each has a
    // value with an error, so a case without a label is not the case of a `default`
    // label.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(n: Int) { switch (n) { case : break; } }",
        "20001");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(n: Int) { switch (n) { let x = 1; default: break; } }",
        "20001");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(n: Int) { switch (n) { let x = 1; default: break; } }",
        "(BlockStmt (Switch (Read n) (SwitchCase (ErrorExpr) (BlockStmt (LocalLet x:Int 1))) "
        "(SwitchCase (BlockStmt (Break)))))");

    // A `break` without a label leaves the `switch` statement, and a `continue`
    // continues the loop around it. A `break` with the label of that loop leaves the
    // loop, which the rendering writes as `outer:1`.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(n: Int) { a: while (true) { switch (n) { case 0: break; case 1: continue; "
        "default: break a; } } }",
        "(BlockStmt (While true (BlockStmt (Switch (Read n) (SwitchCase 0 (BlockStmt (Break))) "
        "(SwitchCase 1 (BlockStmt (Continue))) (SwitchCase (BlockStmt (Break outer:1)))))))");

    // A `continue` cannot continue a `switch` statement, with or without a label, and
    // the report of a label says which statements each kind of jump can leave or
    // continue.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(n: Int) { switch (n) { case 0: continue; } }",
        "30004");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(n: Int) { a: switch (n) { case 0: continue a; } }",
        "31438");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func f(n: Int) { a: switch (n) { case 0: continue a; } }",
        "the statement with the label 'a' is not a loop"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func f() { a: { while (true) { break a; } } }",
        "the statement with the label 'a' is not a loop or a `switch` statement"));

    // The statements of a case are a block of their own, so a variable of one case is
    // not in scope in the next.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(n: Int) -> Int { switch (n) { case 0: let x = 1; break; case 1: return x; } "
        "return 0; }",
        "30015");

    // The subject has the type `Int`, the type `UInt` or the type of an enum, and the
    // value of a `case` label has the type of the subject.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(n: UInt) { switch (n) { case 1u: break; case 2: break; default: break; } }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(b: Bool) { switch (b) { case true: break; } }",
        "30607");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { a } func f(e: E) { switch (e) { case 1: break; } }",
        "30019");

    // No value stands in two `case` labels of one statement, and a statement has at
    // most one `default` label.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(n: Int) { switch (n) { case 1: break; case 1: break; } }",
        "30605");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(n: Int) { switch (n) { default: break; default: break; } }",
        "30602");

    // The value of a `case` label is the compile-time value of its expression, so a
    // label can state a call of an arithmetic operator with constant arguments, or a
    // compile-time constant. Two labels whose expressions have one value state that
    // value twice.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "@Compile let two = 2; "
        "func f(n: Int) { switch (n) { case 1 + 2: break; case two * two: break; } }",
        "(BlockStmt (Switch (Read n) (SwitchCase 3 (BlockStmt (Break))) (SwitchCase 4 (BlockStmt "
        "(Break)))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(n: Int) { switch (n) { case 3: break; case 1 + 2: break; } }",
        "30605");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(n: Int) { switch (n) { case 1 / 0: break; } }",
        "30002");

    // An expression that reads something that the program computes is no compile-time
    // constant. The checker reports a value that depends on a generic value parameter
    // as not supported, because it is no constant of the declaration, and a pattern
    // that is no expression as well.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(n: Int) { switch (n) { case n: break; } }",
        "31442");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f<let N: Int>(n: Int) { switch (n) { case N: break; } }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f<let N: Int>(n: Int) { switch (n) { case N + 1: break; } }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(n: Int) { switch (n) { case _: break; } }",
        "31431");
}

// The test `statementsCheckDeferAndDiscard` checks `defer` and `discard` statements:
// the nodes that they give, and what the checker requires of a deferred statement.
//
SLANG_UNIT_TEST(statementsCheckDeferAndDiscard, NoRenderApi)
{
    // A `Defer` holds its deferred statement, and a `Discard` holds nothing.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g() {} func f(c: Bool) { defer g(); if (c) discard; }",
        "(BlockStmt (Defer (ExprStmt (Call g))) (If (Read c) (Discard)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(c: Bool) { while (c) { defer { switch (1) { case 1: break; } } defer defer "
        "discard; } }",
        "(BlockStmt (While (Read c) (BlockStmt (Defer (BlockStmt (Switch 1 (SwitchCase 1 "
        "(BlockStmt (Break)))))) (Defer (Defer (Discard))))))");

    // A jump in a deferred statement can leave a statement inside the deferred
    // statement, and a jump after the `defer` statement can leave a statement around
    // it.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(c: Bool) { defer { while (c) { break; } } }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g() {} func f(c: Bool) { while (c) { defer g(); break; } }",
        "");

    // The checker reports a jump in a deferred statement that would leave or continue
    // a statement around the `defer` statement, with a label or without one. It
    // reports a jump that finds no statement at all as it does outside a `defer`
    // statement.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(c: Bool) { while (c) { defer { break; } } }",
        "30108");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(c: Bool) { a: while (c) { defer { break a; } } }",
        "30108");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(c: Bool) { while (c) { defer { continue; } } }",
        "30109");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { defer { break; } }", "30003");

    // The checker reports a `return` in a deferred statement, and nothing about the
    // value of that `return`.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { defer { return; } }", "30110");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> Int { defer { return missing; } return 1; }",
        "30110");
}

// The test `statementsCheckErrorHandling` checks `throw`, `try` and `do`-`catch`: the
// nodes that they give, and where the checker lets a thrown error go.
//
SLANG_UNIT_TEST(statementsCheckErrorHandling, NoRenderApi)
{
    // A `throw` statement is a `Throw` of the thrown error, and a `try` before a call
    // of a function that throws is a `Try` of the call. A thrown error that no clause
    // takes leaves a function whose error type is the type of the thrown error.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "enum E { case bad; } func f(a: Int) throws E -> Int { if (a < 0) throw E.bad; return a; }",
        "(BlockStmt (If (Call <<Int> (Read a) 0) (Throw E.bad)) (Return (Read a)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "enum E { case bad; } func g(a: Int) throws E -> Int { return a; } "
        "func f() throws E -> Int { let b = try g(1); return b + (try g(2)); }",
        "(BlockStmt (LocalLet b:Int (Try (Call g 1))) (Return (Call +<Int> (Read b) "
        "(Try (Call g 2)))))");

    // A `throw` is also a statement of its own where it is the initializer or the step
    // of a `for` statement.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "enum E { case bad; } func f() throws E { for (throw E.bad; true; throw E.bad) { } }",
        "(BlockStmt (BlockStmt (Throw E.bad) (For true (BlockStmt) (Throw E.bad))))");

    // An application of an operator is a call, so a `try` can stand before an
    // application of an operator whose function throws.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "enum E { case bad; } struct S { var x: Int; } "
        "func +(a: S, b: S) throws E -> S { return a; } "
        "func f(s: S) throws E -> S { return try (s + s); }",
        "(BlockStmt (Return (Try (Call + (Read s) (Read s)))))");

    // A `do`-`catch` statement is a `DoCatch` of its `do` statement and of a
    // `CatchClause` for each clause. A clause with a parameter takes the thrown errors
    // of the type of the parameter, and its statement can read the parameter. A clause
    // without a parameter, with or without parentheses, takes the thrown errors of
    // every type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "enum E { case bad; } func g(a: Int) throws E -> Int { return a; } "
        "func f() -> Int { do { return try g(1); } catch (e: E) { let c = e; return 0; } }",
        "(BlockStmt (DoCatch (BlockStmt (Return (Try (Call g 1)))) (CatchClause e:E (BlockStmt "
        "(LocalLet c:E (Read e)) (Return 0)))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "enum E { case bad; } enum D { case odd; } "
        "func f() { do { throw E.bad; } catch (d: D) { } catch { } }",
        "(BlockStmt (DoCatch (BlockStmt (Throw E.bad)) (CatchClause d:D (BlockStmt)) "
        "(CatchClause (BlockStmt))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "enum E { case bad; } func f() { do { throw E.bad; } catch () { } }",
        "(BlockStmt (DoCatch (BlockStmt (Throw E.bad)) (CatchClause (BlockStmt))))");

    // The statement of a clause cannot write the parameter of the clause.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func f() { do { throw E.bad; } catch (e: E) { e = E.bad; } }",
        "30011");

    // The clauses take the thrown errors of the `do` statement alone: a thrown error
    // that arises in the statement of a clause goes on to what is around the
    // `do`-`catch` statement.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func f() { do { throw E.bad; } catch (e: E) { throw e; } }",
        "30115");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } "
        "func f() { do { do { throw E.bad; } catch (e: E) { throw e; } } catch { } }",
        "");

    // A thrown error that no clause takes has to leave a callable whose error type is
    // the type of the thrown error.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func f() { throw E.bad; }",
        "30115");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func g() throws E {} func f() { try g(); }",
        "30093");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } enum D { case odd; } func f() throws D { throw E.bad; }",
        "30116");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } enum D { case odd; } func g() throws E {} "
        "func f() throws D { do { try g(); } catch (d: D) { } }",
        "30116");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func g() throws E -> Int { return 1; } @Global let v: Int = try g();",
        "30093");

    // A term outside a body stands in no callable, so nothing takes the error that a
    // `try` term there lets through: the type of a parameter, the type of a field, the
    // type of a type alias, and a generic argument of a base. A call there that throws
    // needs its `try` all the same.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g() throws Int -> Int { throw 1; } func f(a: Int[try g()]) {}",
        "30093");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g() throws Int -> Int { throw 1; } struct T { var a: Int[try g()]; }",
        "30093");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g() throws Int -> Int { throw 1; } typealias A = Int[try g()];",
        "30093");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I<let N: Int> {} func g() throws Int -> Int { throw 1; } "
        "struct S : I<try g()> {}",
        "30093");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g() throws Int -> Int { throw 1; } struct T { var a: Int[g()]; }",
        "30094");

    // A thrown error cannot leave a deferred statement: only a `catch` clause in the
    // deferred statement can take it.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func f() throws E { defer { throw E.bad; } }",
        "30113");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func g() throws E {} func f() throws E { defer try g(); }",
        "30114");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func g() throws E {} "
        "func f() { do { defer { try g(); } } catch { } }",
        "30114");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func g() throws E {} "
        "func f() { defer { do { try g(); } catch { } } }",
        "");

    // A thrown error whose type has an error gets the one diagnostic for that type,
    // and none about where it goes, in a deferred statement too. `verifyBodyNode`
    // accepts the body that the checker gives.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { defer { throw nope; } }", "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g() throws Nope {} func f() { defer { try g(); } }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func h() -> Nope {} func f() { defer { throw h(); } }",
        "30015");

    // A call of a function that throws needs a `try`, and a `try` needs such a call,
    // of a function or of a constructor.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func g() throws E {} func f() throws E { g(); }",
        "30094");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func g() {} func f() { try g(); }", "30091");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var x: Int; init(a: Int) { x = a; } } func f() { let s = try S(1); }",
        "30091");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Int { return try 1; }", "30090");

    // A `try` covers the one call that is its operand. A call among the arguments of
    // that call needs a `try` of its own, and an application of `&&` is no call.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func g(a: Int) throws E -> Int { return a; } "
        "func f() throws E { let c = try (g(1) + 1); }",
        "30094");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func f(a: Bool, b: Bool) throws E { let c = try (a && b); }",
        "30090");

    // A `try` before a call whose arguments leave several candidates stays with the
    // pending call until the type that is expected of the call chooses the callee.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "enum E { case bad; } func g(a: Int) throws E -> Int { return a; } "
        "func g(a: Float) throws E -> Float { return a; } "
        "func f() throws E -> Float { return try g(1); }",
        "(BlockStmt (Return (Try (Call g 1))))");

    // The checker does not handle a `throw` that is not a statement of its own.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func f(c: Bool) throws E -> Int { return c ? 1 : (throw E.bad); }",
        "31431");

    // The checker does not handle a clause whose parameters are neither none nor one
    // plain parameter: two parameters, or a parameter with an external label, a
    // default value or a passing mode. It does not check the statement of such a
    // clause, so a use of a parameter there gets no report of its own.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func f() { do { throw E.bad; } catch (a: E, b: E) { let c = a; } }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func f() { do { throw E.bad; } catch (l e: E) { let c = e; } }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } "
        "func f() { do { throw E.bad; } catch (e: E = E.bad) { let c = e; } }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func f() { do { throw E.bad; } catch (e: inout E) { let c = e; } }",
        "31431");

    // A parameter that lacks its type gets the one diagnostic of the parser, and a
    // parameter whose type has an error gets the one diagnostic for that type. The
    // clause declares its variable all the same, so a use of the variable gets no
    // report of its own.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func f() { do { throw E.bad; } catch (e) { let c = e; } }",
        "20001");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case bad; } func f() { do { throw E.bad; } catch (e: Nope) { let c = e; } }",
        "30015");
}

// The test `expressionsCheckAccessesOfPlaces` checks what a place allows: a field
// allows what its instance and its own keyword allow, and a parameter that takes a
// place takes one that allows what the callee does to it.
//
SLANG_UNIT_TEST(expressionsCheckAccessesOfPlaces, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var x: Int; } func f() { var s: S; s.x = 1; }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { let x: Int; } func f() { var s: S; s.x = 1; }",
        "30011");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var x: Int; } func f() { let s: S; s.x = 1; }",
        "30011");

    // A constructor gives each field of its instance a value, a `let` field included.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { let x: Int; init() { x = 1; } }",
        "");

    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: inout Int) {} func f() { var x = 1; g(x); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: inout Int) {} func f() { let x = 1; g(x); }",
        "30047");

    // A parameter that takes a place takes only a place when its type has an error
    // too: the type is reported once, a place of any type can be passed, and an
    // argument that is no place is a second mistake.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: inout Missing) {} func f() { var x = 1; g(x); }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: inout Missing) {} func f() { g(1); }",
        "30015 30047");
}

// The test `literalsOutsideRangeOfTypeGiveWarnings` checks that the checker warns about
// a floating-point literal that is outside the range of the type that the literal
// takes, and that the literal then has a value that the type has.
//
SLANG_UNIT_TEST(literalsOutsideRangeOfTypeGiveWarnings, NoRenderApi)
{
    // A literal without a suffix is tested against the range of the type that it takes:
    // its default type, or the type that is expected of it.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Float { return 1e40; }", "40009");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Float { return 1e-50; }", "40010");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Float { return 1e30; }", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let x = 1e40; }", "40009");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Half { return 1e10; }", "40009");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Half { return 1e-20; }", "40010");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Double { return 1e300; }", "");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() -> Double { return 1e300; }",
        "(BlockStmt (Return 1e+300))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> Double { return 1e400; }",
        "40009");

    // A literal whose digits state a number above zero that no type holds is too small
    // for every type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> Double { return 1e-400; }",
        "40010");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> Double { return 1e-400lf; }",
        "40010");

    // A literal gets one warning, however many candidates of a call take it: a
    // candidate that is judged reports in a universe that the call discards.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: Float) {} func g(a: Int) {} func f() { g(1e40); }",
        "40009");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let x = 1e40 + 1.0; }", "40009");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> Half { return 1e10 + 1.0; }",
        "40009");

    // A literal with a suffix is tested against the range of the type that its suffix
    // states.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Half { return 1e5h; }", "40009");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Half { return 1e-9h; }", "40010");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Half { return 1e4h; }", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Double { return 1e300lf; }", "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> Double { return 1e400lf; }",
        "40009");
}

// The test `subscriptsOfArraysDenoteElements` checks the subscript terms whose base
// is a value or a place of an array type.
//
SLANG_UNIT_TEST(subscriptsOfArraysDenoteElements, NoRenderApi)
{
    // An element of an array that is a place is a place, which allows what the array
    // allows.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: inout Int[3], i: Int) { a[i] = a[0]; }",
        "(BlockStmt (Write (Element a (Read i)) (Read (Element a 0))))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(a: Int[3]) { a[0] = 1; }", "30011");

    // An element of an array that is a value is a value.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g(a: Int[3]) -> Int[3] { return a; } "
        "func f(a: Int[3]) -> Int { return g(a)[1]; }",
        "(BlockStmt (Return (Element (Call g (Read a)) 1)))");

    // A call infers generic arguments from the element type and from the element
    // count of an argument that is an array.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g<T, let N: Int>(a: T[N]) -> T { return a[0]; } "
        "func f(a: Float[4]) -> Float { return g(a); }",
        "(BlockStmt (Return (Call g<Float32, 4> (Read a))))");

    // The type of an element is the element type of the array.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Float[4]) -> Int { return a[0]; }",
        "30019");

    // An array takes one index, of any integer type. An index of another type gets the
    // report that it is no `Int`, which is the type that an integer literal has as an
    // index.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int[3], u: UInt) -> Int { return a[u]; }",
        "(BlockStmt (Return (Read (Element a (Read u)))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int[3], u: UInt64, i: Int8) -> Int { return a[u] + a[i] + a[2]; }",
        "(BlockStmt (Return (Call +<Int> (Call +<Int> (Read (Element a (Read u))) "
        "(Read (Element a (Read i)))) (Read (Element a 2)))))");

    // The type `Int` is expected of an index before any other integer type, so it
    // decides an index that waits for the type that is expected of it: here a call of
    // functions that differ in their result types.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func pick() -> Int { return 1; } func pick() -> Float { return 1.0; } "
        "func f(a: Int[3]) -> Int { return a[pick()]; }",
        "(BlockStmt (Return (Read (Element a (Call pick)))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Int[3], b: Bool) -> Int { return a[b]; }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Int[3]) -> Int { return a[1.5]; }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Int[3]) -> Int { return a[0, 1]; }",
        "30900");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Int[3]) -> Int { return a[]; }",
        "31431");

    // The checker does not handle the subscripts that a type declares yet.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S {} func f(s: S) -> Int { return s[0]; }",
        "31431");

    // A subscript term whose base is a type is an array type in an expression too,
    // and a type is no value.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Int { return Int[3]; }", "31435");
}

// The test `callsOfArrayTypesCreateArrays` checks the calls whose callee is an array
// type.
//
SLANG_UNIT_TEST(callsOfArrayTypesCreateArrays, NoRenderApi)
{
    // A call of an array type states the value of each element, and the element type
    // is expected of each argument.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(x: Float) -> Float[3] { return Float[3](x, 2, 3.5); }",
        "(BlockStmt (Return (MakeArray (Read x) 2 3.5)))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> Int[2] { return Int[2](1, 2.5); }",
        "30019");

    // The callee `T[]` is the type of the arrays of as many elements as the call
    // states arguments.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> Int[3] { return Int[](1, 2, 3); }",
        "");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() -> Int[0] { return Int[](); }",
        "(BlockStmt (Return (MakeArray)))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> Int[3] { return Int[](1, 2); }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} func f() { let a = I[](1, 2); }",
        "30060");

    // A call with another number of arguments than the array type has elements is a
    // call that the type does not take.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> Int[3] { return Int[3](1, 2); }",
        "39999");

    // The checker cannot compare the number of the arguments with an element count
    // that is a generic value parameter.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f<let N: Int>() { let a = Int[N](1, 2); }",
        "31431");

    // The creation of an array throws nothing.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { let a = try Int[2](1, 2); }",
        "30091");

    // A callee with an error gets the report of that error alone: an array type whose
    // element type is a tuple with an element that is undefined, and a tuple with such
    // an element.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { let a = (Undefined, Int)[](1); }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: Int) {} func f() { let a = (undefined, g)(1); }",
        "30015");
}

//
// # Statements
//

// The test `statementsDeclareLocalsInOrder` checks that a local variable is in scope
// after its statement and inside the blocks that follow, and nowhere else, that a
// variable of the initializer of a `for` statement is in scope for that statement
// alone, and that a local variable needs a type or an initial value.
//
SLANG_UNIT_TEST(statementsDeclareLocalsInOrder, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() -> Int { let x = 1; { let y = x; } return x; }",
        "(BlockStmt (LocalLet x:Int 1) (BlockStmt (LocalLet y:Int (Read x))) (Return (Read x)))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let x = y; let y = 1; }", "30015");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let x = x; }", "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> Int { { let y = 1; } return y; }",
        "30015");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let x: Int; }", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let x; }", "31433");

    // A label on a statement that declares a variable does not end the scope of the
    // variable: the statement beneath the label is a statement of the block.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() -> Int { a: let x = 1; b: c: var y = x; return y; }",
        "(BlockStmt (LocalLet x:Int 1) (LocalVar y:Int (Read x)) (Return (Read y)))");

    // The initializer of a `for` statement and the loop are the statements of a block
    // of their own, so the variable of the initializer is in scope for the condition,
    // the step and the body, and for nothing after the statement.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(n: Int) { for (var i = 0; i < n; i += 1) { let x = i; } }",
        "(BlockStmt (BlockStmt (LocalVar i:Int 0) (For (Call <<Int> (Read i) (Read "
        "n)) (BlockStmt (LocalLet x:Int (Read i))) (ExprStmt (Call +=<Int> i 1)))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() -> Int { for (var i = 0; i < 3; i += 1) {} return i; }",
        "30015");

    // The condition of a `do`-`while` statement is outside the body.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { do { let d = true; } while (d); }",
        "30015");
}

// The test `statementsCheckForIn` checks `for`-`in` statements: the node that one
// gives, and what the checker requires of its pattern and of its sequence.
//
SLANG_UNIT_TEST(statementsCheckForIn, NoRenderApi)
{
    // A `for`-`in` statement over an array gives a `ForIn`, which holds the variable
    // of the statement with the element type of the array, then the value of the
    // array, and then the body. The sequence can be any expression whose value is
    // an array.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int[3]) -> Int { var t = 0; for (x in a) { t += x; } return t; }",
        "(BlockStmt (LocalVar t:Int 0) (ForIn x:Int (Read a) (BlockStmt (ExprStmt "
        "(Call +=<Int> t (Read x))))) (Return (Read t)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g() -> Float[2] { return Float[](1.5, 2.5); } "
        "func f() -> Float { var t = 0.0; for (x in g()) { t += x; } return t; }",
        "(BlockStmt (LocalVar t:Float32 0) (ForIn x:Float32 (Call g) (BlockStmt "
        "(ExprStmt (Call +=<Float32> t (Read x))))) (Return (Read t)))");

    // A `ForIn` is a loop, which a `break` leaves and a `continue` continues.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int[3]) { outer: for (x in a) { for (y in a) { continue outer; } break; } }",
        "(BlockStmt (ForIn x:Int (Read a) (BlockStmt (ForIn y:Int (Read a) (BlockStmt (Continue "
        "outer:1))) (Break))))");

    // The variable is in scope in the body alone, and the program cannot change it.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Int[3]) { for (x in a) { } x; }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Int[3]) { for (x in a) { x = 1; } }",
        "30011");

    // The pattern can state the type of the variable, which is the element type of
    // the array.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(a: Int[3]) { for (x: Int in a) { } }",
        "(BlockStmt (ForIn x:Int (Read a) (BlockStmt)))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Int[3]) { for (x: Float in a) { } }",
        "30019");

    // The checker handles a sequence that is an array, and a pattern that is a name.
    // It does not check the body of a statement whose pattern is not a name, in
    // which the names of the pattern would be undefined.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { for (x in 5) { } }", "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f(a: Int[3]) { for ((p, q) in a) { p; } }",
        "31431");

    // A sequence with an error gets no second report, and the checker still reports
    // the mistakes of the body.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { for (x in undefinedName) { x; undefinedToo; } }",
        "30015 30015");
}

// The test `statementsCheckControlFlow` checks assignments, conditions, loops, jumps,
// `return` statements and expression statements.
//
SLANG_UNIT_TEST(statementsCheckControlFlow, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(n: Int) -> Int { var i = 0; while (i < n) { i = i + 1; "
        "if (i > 9) { break; } else { continue; } } return i; }",
        "(BlockStmt (LocalVar i:Int 0) (While (Call <<Int> (Read i) (Read n)) "
        "(BlockStmt (Write i (Call +<Int> (Read i) 1)) (If (Call ><Int> (Read i) 9) "
        "(BlockStmt (Break)) (BlockStmt (Continue))))) (Return (Read i)))");

    // A `for` statement without an initializer is a `For` alone, one without a
    // condition has the constant `true` as its condition, and one without a step has
    // no third node.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(n: Int) -> Int { var i: Int; for (i = 0; i < n; i = i + 1) continue; "
        "for (;;) { break; } return i; }",
        "(BlockStmt (LocalVar i:Int) (BlockStmt (Write i 0) (For (Call <<Int> (Read "
        "i) (Read n)) (Continue) (Write i (Call +<Int> (Read i) 1)))) (For true "
        "(BlockStmt (Break))) (Return (Read i)))");

    // A `DoWhile` holds its condition first, as every loop does.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f(n: Int) { var i = n; do { i -= 1; if (i == 5) continue; } while (i > 0); }",
        "(BlockStmt (LocalVar i:Int (Read n)) (DoWhile (Call ><Int> (Read i) 0) "
        "(BlockStmt (ExprStmt (Call -=<Int> i 1)) (If (Call ==<Int> (Read i) 5) "
        "(Continue)))))");

    // The condition of a `for` statement and of a `do`-`while` statement is a `Bool`.
    // The step of a `for` statement meets what its statement requires: an expression
    // gives no value that would be lost, and an assignment writes to a place that
    // allows writing.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { for (;1;) {} }", "30019");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { do {} while (1); }", "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { for (var i = 0; i < 3; i) {} }",
        "31436");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { for (let i = 0; i < 3; i = i + 1) {} }",
        "30011");

    // The parser reports a `do` statement without its `while` clause, and the checker
    // adds nothing.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { do {} }", "20001");

    // A label has no body node, and a jump with a label names a loop or a `switch`
    // statement around it that the label stands on. The rendering writes `outer:1` for
    // a jump that names the loop around the innermost one.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() { outer: while (true) { inner: for (;;) { continue outer; } break outer; } }",
        "(BlockStmt (While true (BlockStmt (For true (BlockStmt (Continue outer:1))) "
        "(Break))))");

    // Each of several labels on one loop names the loop.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f() { a: b: while (true) { while (true) { break a; } continue b; } }",
        "(BlockStmt (While true (BlockStmt (While true (BlockStmt (Break outer:1))) "
        "(Continue))))");

    // A jump with a label needs a statement around it that has the label, and that is
    // a loop, or a `switch` statement for a `break`. The report of a `continue` does
    // not speak of a `break`.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { while (true) { break missing; } }",
        "31437");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { a: while (true) {} while (true) { continue a; } }",
        "31437");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f() { a: { while (true) { break a; } } }",
        "31438");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func f() { while (true) { continue missing; } }",
        "no statement around this one has the label 'missing'"));
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { a: { break; } }", "30003");

    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(a: Int) { a = 1; }", "30011");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { let x = 1; x = 2; }", "30011");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(a: out Int) { a = 1; }", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { var x = 1; x = true; }", "30019");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { if (1) {} }", "30019");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { break; }", "30003");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { continue; }", "30004");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() -> Int { return; }", "30006");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { return 1; }", "30019");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { return; }", "");

    // An expression that gives a value is no statement, because the value would be
    // lost.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g() -> Int { return 1; } func f() { g(); }",
        "31436");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func g() {} func f() { g(); }", "");
}

//
// # Generic Arguments
//

// The test `genericArgumentsSpecializeDeclarations` checks that a term with a generic
// argument list names its generic declaration with those arguments, and that the type
// of what the term names then has each argument in the place of its generic parameter.
//
SLANG_UNIT_TEST(genericArgumentsSpecializeDeclarations, NoRenderApi)
{
    // Inside a generic declaration, the type of its instances is the declaration with
    // its own generic parameters as the arguments.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct Box<T> { var v: T; init(a: T) { v = a; } func get() -> T { return v; } }",
        "(Generic name:Box parameters:[(GenericTypeParam name:T)] inner:(Struct members:[(Field "
        "name:v Signature:{T}) (Constructor Signature:{(T) -> Box<T>} Body:{(BlockStmt (Write "
        "(Member (ThisExpr) v) (Read a)))} parameters:[(Param name:a Signature:{T})]) (Func "
        "name:get Signature:{(Box<T>) -> T} Body:{(BlockStmt (Return (Read (Member (ThisExpr) "
        "v))))})]))");

    // A call of a generic function, of a constructor of a generic struct and of a
    // function of such a struct each take the types of their parameters and of their
    // result from the generic arguments.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func id<T>(a: T) -> T { return a; } func f() -> Int { return id<Int>(1); }",
        "(BlockStmt (Return (Call id<Int> 1)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct Box<T> { var v: T; init(a: T) { v = a; } func get() -> T { return v; } } "
        "func f() -> Int { let b = Box<Int>(2); return b.get(); }",
        "(BlockStmt (LocalLet b:Box<Int> (Call Box<Int>.<Constructor> 2)) (Return (Call "
        "Box<Int>.get (Read b))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct Box<T> { var v: T; } func f(b: Box<Int>) -> Int { var c = b; c.v = 3; return "
        "c.v; }",
        "(BlockStmt (LocalVar c:Box<Int> (Read b)) (Write (Member c v) 3) (Return (Read (Member "
        "c v))))");

    // A generic member of a generic type takes the arguments of both.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct Pair<A, B> { func swap<C>(c: C) -> C { return c; } } "
        "func f(p: Pair<Int, Bool>) -> Float { return p.swap<Float>(1.5); }",
        "(BlockStmt (Return (Call Pair<Int, Bool>.swap<Float32> (Read p) 1.5)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct Outer<A> { static func make<B>(a: A, b: B) -> A { return a; } } "
        "func f() -> Int { return Outer<Int>.make<Float>(1, 2.5); }",
        "(BlockStmt (Return (Call Outer<Int>.make<Float32> 1 2.5)))");

    // A generic type alias, and a type alias of a generic type, denote their type with
    // the arguments in it.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "typealias Two<T> = (T, T); struct Box<T> { typealias Elem = T; } "
        "@Global var g: Two<Int>; @Global var h: Box<Bool>.Elem;",
        "(Generic name:Two parameters:[(GenericTypeParam name:T)] inner:(TypeAlias "
        "Signature:{(T, T)})) (Generic name:Box parameters:[(GenericTypeParam name:T)] "
        "inner:(Struct members:[(TypeAlias name:Elem Signature:{T})])) (GlobalVar name:g "
        "Signature:{(Int, Int)}) (GlobalVar name:h Signature:{Bool})");

    // A case of a generic enum has the enum with its arguments as its type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "enum Option<T> { case none; case some; } func f() { let o = Option<Int>.none; }",
        "(BlockStmt (LocalLet o:Option<Int> Option<Int>.none))");

    // The generic arguments choose among the generic functions of one name by the number
    // of their generic parameters.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g<T>(a: T) -> T { return a; } func g<T, U>(a: T, b: U) -> U { return b; } "
        "func f() -> Float { return g<Int, Float>(1, 2.5); }",
        "(BlockStmt (Return (Call g<Int, Float32> 1 2.5)))");
}

// The test `genericArgumentsReportMisuse` checks the diagnostics for a generic argument
// list that its term cannot take, and the generic declarations whose arguments the
// checker does not support yet.
//
SLANG_UNIT_TEST(genericArgumentsReportMisuse, NoRenderApi)
{
    // The arguments are as many as the generic parameters.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<T> {} @Global var g: V<Int, Int>;",
        "30438");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T>(a: T) -> T { return a; } func g<T, U>(a: T, b: U) -> T { return a; } "
        "func f() -> Int { return g<Int, Float, Bool>(1, 2.5); }",
        "30438");

    // The count of the arguments comes before what the checker supports. A function
    // that does not take the number of the arguments is no candidate, even when the
    // checker could not judge it, and a declaration that the checker cannot judge
    // still gets the report of a wrong count.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T>(a: T) where T == Int {} func g<T, U>(a: T, b: U) {} "
        "func f() { g<Int, Float>(1, 2.5); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T>(a: T) where T == Int {} func g<T, U>(a: T, b: U) {} "
        "func f() { g<Int>(1); }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<T> where T == Int {} @Global var g: V<Int, Int>;",
        "30438");

    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<each T> {} @Global var g: V<Int, Int>;",
        "31431");

    // The diagnostic counts the declared parameters, and not the witness parameter
    // of a constraint.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I {} struct V<T: I> {} @Global var g: V<Int, Int>;",
        "it expects 1 parameter(s) but the call provides 2 argument(s)"));

    // Only a generic declaration takes generic arguments.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S {} @Global var g: S<Int>;", "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func plain() {} func f() { plain<Int>(); }",
        "39999");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(a: Int) { let b = a<Int>; }", "39999");

    // An argument that names nothing gives the one diagnostic for its name.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<T> {} @Global var g: V<Nope>;",
        "30015");

    // Two specializations of one generic type with different arguments are different
    // types, and the arguments of a generic function decide what its call takes.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct Box<T> { var v: T; } func f(a: Box<Int>) { var b: Box<Float> = a; }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T>(a: T) -> T { return a; } func f() -> Int { return g<Int>(1.5); }",
        "30019");

    // The checker does not support generic arguments for a declaration that states a
    // `where` clause whose proposition is no conformance, or that has a pack
    // parameter, and it does not support generic arguments that leave out the
    // argument of a parameter with a default value.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<T> where T == Int {} @Global var g: V<Int>;",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<each T> {} @Global var g: V<Int>;",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<T, U = Int> {} @Global var g: V<Int>;",
        "31431");
}

// The test `genericValueParametersAcceptCompileTimeValues` checks the generic
// arguments of value parameters, and the use of a value parameter as a value.
//
SLANG_UNIT_TEST(genericValueParametersAcceptCompileTimeValues, NoRenderApi)
{
    // The argument of a value parameter is an integer literal, or a value parameter
    // that the term can name. A reference to a generic declaration at such an
    // argument holds the argument as a value, and two references to one declaration
    // at the same arguments are one type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct V<let N: Int> { var x: Int; } "
        "func g<let M: Int>(a: V<M>) -> V<M> { return a; } "
        "func f(v: V<3>) -> V<3> { return g<3>(v); }",
        "(BlockStmt (Return (Call g<3> (Read v))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} func f(a: V<3>) -> V<4> { return a; }",
        "30019");

    // A value parameter is a value of its type in an expression.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f<let N: Int>(a: Int) -> Int { return a + N; }",
        "(BlockStmt (Return (Call +<Int> (Read a) N)))");

    // A type parameter accepts a type, and a value parameter accepts a compile-time
    // value of its type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} @Global var g: V<Int>;",
        "31435");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} func f<T>(a: V<T>) {}",
        "31435");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct P<T, let N: Int> {} @Global var g: P<3, 4>;",
        "30060");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} @Global var g: V<3, 4>;",
        "30438");

    // Generic arguments choose among overloaded functions by what each parameter
    // accepts as well as by their count.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct V<let N: Int> {} func g<T>(x: T) -> Int { return 1; } "
        "func g<let N: Int>(x: V<N>) -> Int { return N; } "
        "func f(v: V<3>) -> Int { return g<3>(v) + g<Int>(2); }",
        "(BlockStmt (Return (Call +<Int> (Call g<3> (Read v)) (Call g<Int> 2))))");

    // The language allows a value parameter of an integer type or of an enum type, and
    // the type of the parameter is its classifier: an argument is an expression of that
    // type. The type of an enum that is generic, or that a generic declaration holds,
    // states generic arguments, and is not supported as the type of a value parameter
    // yet.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct V<let B: Bool> {}", "30624");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "struct V<let N: UInt> {}",
        "a generic value parameter of an integer type other than 'Int'"));
    SLANG_CHECK_RENDERING(
        renderFacts,
        "enum E { a, b } struct V<let N: E> {} @Global var g: V<E.b>;",
        "(Enum name:E members:[(EnumCase name:a Signature:{E}) (EnumCase name:b Signature:{E})]) "
        "(Generic name:V parameters:[(GenericValueParam name:N Signature:{E})] inner:(Struct)) "
        "(GlobalVar name:g Signature:{V<E.b>})");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { a } struct V<let N: E> {} @Global var g: V<1>;",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { a } struct V<let N: Int> {} @Global var g: V<E.a>;",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { a } struct V<let N: E> { func m() -> V<N> { return this; } }",
        "");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "enum E<T> { a } struct V<T, let N: E<T>> {}",
        "a generic value parameter whose type is an enum that is generic or that a generic "
        "declaration holds"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "struct Box<T> { enum E { a } struct V<let N: E> {} }",
        "a generic value parameter whose type is an enum that is generic or that a generic "
        "declaration holds"));

    // An argument between parentheses is the argument itself. An argument of another
    // type than the parameter is a type mismatch, whatever its form.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct V<let N: Int> {} @Global var g: V<(3)>;",
        "(Generic name:V parameters:[(GenericValueParam name:N Signature:{Int})] inner:(Struct)) "
        "(GlobalVar name:g Signature:{V<3>})");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} @Global var g: V<1.5>;",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} @Global var g: V<true>;",
        "30019");

    // An argument that is a call which several functions are applicable to, none of
    // which returns the type of the parameter, is reported as the ambiguous call that
    // it is.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func h(a: Int, b: Float) -> Float { return b; } "
        "func h(a: Float, b: Int) -> Float { return a; } "
        "struct V<let N: Int> {} @Global var g: V<h(1, 1)>;",
        "ambiguous call to 'h' with arguments of type (Int, Int)"));

    // The value of an argument must be known at link time. The value of a global
    // variable or of a parameter is known only when the program runs, and so is the
    // value of an expression that reads one.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} @Global var n: Int; @Global var g: V<n>;",
        "31442");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<let N: Int>() {} func f(x: Int) { g<x>(); }",
        "31442");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<let N: Int>() {} func f(x: Int) { g<x + 1>(); }",
        "31442");

    // The checker evaluates a call of an arithmetic operator on `Int` whose arguments
    // are constants: the argument is the constant that the operator computes, which
    // wraps to the 32 bits of the type.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct V<let N: Int> {} @Global var g: V<1 + 2>; "
        "@Global var h: V<-(7 / 2) * 2 + 9 % 4>; @Global var w: V<2147483647 + 1>;",
        "(Generic name:V parameters:[(GenericValueParam name:N Signature:{Int})] inner:(Struct)) "
        "(GlobalVar name:g Signature:{V<3>}) (GlobalVar name:h Signature:{V<-5>}) "
        "(GlobalVar name:w Signature:{V<-2147483648>})");

    // A compile-time constant has the value of its initial value, which can name other
    // compile-time constants. Constants that are defined through each other have no
    // value, and the checker reports the cycle.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "@Compile let c = 3; @Compile let d = c * 2; struct V<let N: Int> {} "
        "@Global var g: V<d + c>;",
        "(CompileTimeConstant name:c Signature:{Int} Initializer:{3}) "
        "(CompileTimeConstant name:d Signature:{Int} Initializer:{(Call *<Int> (Read "
        "c) 2)}) (Generic name:V parameters:[(GenericValueParam name:N "
        "Signature:{Int})] inner:(Struct)) (GlobalVar name:g Signature:{V<9>})");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "@Compile let c: Int = d; @Compile let d: Int = c; struct V<let N: Int> {} "
        "@Global var g: V<c>;",
        "31430");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "@Compile let c = d; @Compile let d = c; struct V<let N: Int> {} @Global var g: V<c>;",
        "31430");

    // The initial value of a compile-time constant of a generic declaration is stated
    // in terms of the generic parameters of that declaration, and a reference to the
    // constant has the value at the generic arguments that the reference states.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct S<let N: Int> { @Compile let twice = N * 2; } struct V<let N: Int> {} "
        "func f<let M: Int>(a: V<S<4>.twice>, b: V<S<M>.twice>) { let c = a; let d = b; }",
        "(BlockStmt (LocalLet c:V<8> (Read a)) (LocalLet d:V<M * 2> (Read b)))");

    // A call of an arithmetic operator whose result depends on a generic value
    // parameter is a stuck call: a value of its own, which a type can state as a
    // generic argument. Two calls of one function with the same arguments are one
    // value, and the checker does not know that `N + 1` and `1 + N` are equal.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct V<let N: Int> {} "
        "struct W<let M: Int> { var a: V<M + 1>; var b: V<(M + 1) * 2>; var c: V<-M>; }",
        "(Generic name:V parameters:[(GenericValueParam name:N Signature:{Int})] inner:(Struct)) "
        "(Generic name:W parameters:[(GenericValueParam name:M Signature:{Int})] "
        "inner:(Struct members:[(Field name:a Signature:{V<M + 1>}) "
        "(Field name:b Signature:{V<(M + 1) * 2>}) (Field name:c Signature:{V<-M>})]))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} func f<let N: Int>(a: V<N + 1>) -> V<N + 1> { return a; }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} func f<let N: Int>(a: V<N + 1>) -> V<1 + N> { return a; }",
        "30019");

    // A stuck call becomes the constant that its function computes once the generic
    // arguments of a reference make its arguments constants for which the function
    // gives a value.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct V<let N: Int> {} struct W<let M: Int> { var v: V<(M + 1) * 2>; } "
        "func f(w: W<3>) -> V<8> { let v = w.v; return v; }",
        "(BlockStmt (LocalLet v:V<8> (Read (Member w v))) (Return (Read v)))");

    // A division by a constant that is zero has no value, whatever it divides. The
    // checker reports it once, also when several functions could take the argument.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} @Global var g: V<1 / 0>;",
        "30002");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} struct W<let M: Int> { var v: V<M % 0>; }",
        "30002");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<let N: Int>() {} func g<let N: Int>(a: Int) {} func f() { g<1 / 0>(); }",
        "30002");

    // The checker reports as not supported each argument that is known at link time and
    // that it does not evaluate yet, such as a link-time constant, and a call of a
    // function other than an arithmetic operator on `Int`.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "@Link let c = 3; struct V<let N: Int> {} @Global var g: V<c>;",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func two() -> Int { return 2; } struct V<let N: Int> {} @Global var g: V<two()>;",
        "31431");

    // A call that leaves out an argument passes the default value of the parameter, so
    // the result of the call is known when that default value is.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func h(a: Int = 3) -> Int { return a; } struct V<let N: Int> {} @Global var g: V<h()>;",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "@Global var n: Int; func h(a: Int = n) -> Int { return a; } "
        "struct V<let N: Int> {} @Global var g: V<h()>;",
        "31442");

    // An argument that holds an expression with an error gets the report of that error
    // alone. The checker does not say when such an expression is known, and it does not
    // report a call that it does not evaluate when an argument of the call has an
    // error, whether the generic argument states the call or names a constant whose
    // initial value does. A tuple with an element that has an error is an argument with
    // an error as well.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} @Global var g: V<undefined % 2>;",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func k(a: Int) -> Int { return a; } struct V<let N: Int> {} "
        "@Global var g: V<k(undefined)>;",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func k(a: Int) -> Int { return a; } @Compile let bad: Int = k(undefined); "
        "struct V<let N: Int> {} @Global var g: V<bad>;",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} @Global var g: V<(undefined, Int)>;",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} @Global var g: V<(1, undefined)>;",
        "30015");

    // The checker evaluates the initial value of a constant once for one argument,
    // however many expressions name the constant: each constant of this chain names the
    // one before it twice, and evaluating it for each name would take a time that
    // doubles with each constant.
    //
    {
        const Index countOfConstants = 64;
        StringBuilder text;
        text << "struct V<let N: Int> {} @Compile let c0 = 1; ";
        for (Index i = 1; i <= countOfConstants; i++)
            text << "@Compile let c" << i << " = c" << i - 1 << " - c" << i - 1 << "; ";
        text << "@Global var g: V<c" << countOfConstants << ">;";
        SLANG_CHECK(getDiagnosticIDsOfModule(text.getUnownedSlice()) == "");
    }

    // A candidate whose value parameter has a type with an error keeps the checker
    // from telling which function the generic arguments choose, so the term gets no
    // report of its own, in either order of the candidates.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T>() {} func g<let N: Float>() {} func f() { g<3>(); }",
        "30624");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<let N: Float>() {} func g<T>() {} func f() { g<3>(); }",
        "30624");
}

//
// # Inference of Generic Arguments
//

// The test `callsInferGenericArguments` checks that a call of a generic function that
// states no generic arguments calls the function at the generic arguments that the
// arguments of the call imply.
//
SLANG_UNIT_TEST(callsInferGenericArguments, NoRenderApi)
{
    // An argument with a type of its own gives a generic parameter the type that
    // stands in its place in the type of the argument, at any depth of that type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func id<T>(a: T) -> T { return a; } func f(x: Float) -> Float { return id(x); }",
        "(BlockStmt (Return (Call id<Float32> (Read x))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct Box<T> { var v: T; } func unbox<T>(b: Box<T>) -> T { return b.v; } "
        "func f(b: Box<Int>) -> Int { return unbox(b); }",
        "(BlockStmt (Return (Call unbox<Int> (Read b))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func first<T, U>(p: (T, U)) -> T { return first(p); } "
        "func f(p: (Int, Bool)) -> Int { return first(p); }",
        "(BlockStmt (Return (Call first<Int, Bool> (Read p))))");

    // A place gives the type of the value that it holds.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func set<T>(a: out T, b: T) { a = b; } func f() { var m = 1; set(m, 2); }",
        "(BlockStmt (LocalVar m:Int 1) (ExprStmt (Call set<Int> m 2)))");

    // A literal and a pending call wait for a type, and take the one that an argument
    // with a type of its own gives the generic parameter. Without such an argument,
    // the generic parameter is a default type of one of them: the first, in the order
    // of the arguments, that each of them can have.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func pair<T>(a: T, b: T) -> T { return a; } "
        "func f(x: Float) -> Float { return pair(1, x); }",
        "(BlockStmt (Return (Call pair<Float32> 1 (Read x))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func pair<T>(a: T, b: T) -> T { return a; } func f() -> Float { return pair(1, 2.5); }",
        "(BlockStmt (Return (Call pair<Float32> 1 2.5)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func pair<T>(a: T, b: T) -> T { return a; } func f() -> Int { return pair(1 + 2, 3); }",
        "(BlockStmt (Return (Call pair<Int> (Call +<Int> 1 2) 3)))");

    // A reference to a generic function of a generic type states the generic
    // arguments of the type, and the checker infers those of the function alone.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct Box<T> { func replaced<U>(u: U) -> U { return u; } "
        "static func make<U>(t: T, u: U) -> U { return u; } } "
        "func f(b: Box<Int>) -> Float { return Box<Bool>.make(true, b.replaced(2.5)); }",
        "(BlockStmt (Return (Call Box<Bool>.make<Float32> true (Call Box<Int>.replaced<Float32> "
        "(Read b) 2.5))))");

    // In the code of a generic function, the generic parameters of the function are
    // types like any other. For a function that calls itself, the checker therefore
    // infers the generic parameters of the function, or types that mention them, as
    // the generic arguments.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f<T>(a: T) -> T { return f(a); }",
        "(BlockStmt (Return (Call f<T> (Read a))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct Box<T> { var v: T; } func wrap<U>(u: U) -> Box<U> { return wrap(u); } "
        "func f<T>(a: T, b: Box<T>) -> Int { return f(b, wrap(b)); }",
        "(BlockStmt (Return (Call f<Box<T>> (Read b) (Call wrap<Box<T>> (Read b)))))");
}

// The test `callsPreferLessGeneralCandidates` checks that the checker drops, among
// several applicable candidates of a call, each candidate that another is less general
// than, and that the rules for a pending call choose among the candidates that are
// left.
//
SLANG_UNIT_TEST(callsPreferLessGeneralCandidates, NoRenderApi)
{
    // A function that is not generic is less general than a generic function that
    // declares a generic parameter as the type of the same parameter. The generic
    // function is the only applicable candidate for an argument of another type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g(a: Int) -> Int { return a; } func g<T>(a: T) -> T { return a; } "
        "func f() -> Int { return g(1); }",
        "(BlockStmt (Return (Call g 1)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g(a: Int) -> Int { return a; } func g<T>(a: T) -> T { return a; } "
        "func f() -> Bool { return g(true); }",
        "(BlockStmt (Return (Call g<Bool> true)))");

    // Of two generic functions, one is less general when the other is applicable to
    // arguments of the types of its parameters, and it is not applicable to arguments
    // of the types of the parameters of the other: `Box<T>` is a type that the
    // parameter `a: T` takes, and two parameters of one type `T` are a pair that the
    // parameters `a: T, b: U` take.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct Box<T> { var v: T; } func g<T>(a: T) -> Int { return 1; } "
        "func g<T>(a: Box<T>) -> Int { return 2; } func f(b: Box<Bool>) -> Int { return g(b); }",
        "(BlockStmt (Return (Call g<Bool> (Read b))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g<T, U>(a: T, b: U) -> Int { return 1; } func g<T>(a: T, b: T) -> Int { return 2; } "
        "func f(x: Float) -> Int { return g(x, x); }",
        "(BlockStmt (Return (Call g<Float32> (Read x) (Read x))))");

    // The preference can leave several candidates, and the call is then a pending
    // call. Here the checker drops the generic function, and the type that is
    // expected of the call, or the default type of the literal, chooses between the
    // two functions that are left.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func g(a: Int) -> Int { return a; } func g(a: Float) -> Float { return a; } "
        "func g<T>(a: T) -> T { return a; } "
        "func f() -> Float { let x: Float = g(1); let y = g(1); return x; }",
        "(BlockStmt (LocalLet x:Float32 (Call g 1)) (LocalLet y:Int (Call g 1)) (Return (Read "
        "x)))");

    // A call is ambiguous when neither of two candidates is less general than the
    // other and no rule for a pending call chooses between them.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T>(a: T, b: Int) -> Int { return 1; } func g<T>(a: Int, b: T) -> Int { return 2; } "
        "func f() { let x = g(1, 2); }",
        "39999");

    // The comparison of two candidates is one of types alone, so two candidates that
    // differ in a passing mode and in nothing else are neither less general than the
    // other.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g(a: inout Int) {} func g(a: Int) {} func f() { var x: Int = 1; g(x); }",
        "39999");
}

// The test `callsReportFailedInferenceOrUseExpectedType` checks a call of a generic
// function whose generic arguments the arguments of the call do not imply: the
// diagnostics for such a call, and the generic arguments that the type which is
// expected of the call decides.
//
SLANG_UNIT_TEST(callsReportFailedInferenceOrUseExpectedType, NoRenderApi)
{
    // A term that denotes a type or an interface is no proper value, so no parameter
    // takes it, and it gives a generic type parameter no type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T>(a: T) {} func f() { g(Int); }",
        "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} func g<T>(a: T) {} func f() { g(I); }",
        "39999");

    // A generic function is not applicable when two arguments with types of their own
    // ask one generic parameter to be two types, or when the type of an argument
    // differs from the declared type of its parameter in more than a generic
    // parameter.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func pair<T>(a: T, b: T) -> T { return a; } "
        "func f(x: Float, i: Int) { let y = pair(x, i); }",
        "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct Box<T> { var v: T; } func unbox<T>(b: Box<T>) -> T { return b.v; } "
        "func f(i: Int) { let x = unbox(i); }",
        "39999");

    // A generic function is not applicable either when no argument gives a generic
    // parameter a type: the function has no parameter that mentions the generic
    // parameter, or the argument for that parameter is a literal, and the declared
    // type of the parameter is more than the generic parameter alone.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func make<T>() -> T { return make<T>(); } func f() { let x = make(); }",
        "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct Box<T> { var v: T; } func unbox<T>(b: Box<T>) -> T { return b.v; } "
        "func f() { let x = unbox(1); }",
        "39999");

    // A literal takes the type that another argument gives its generic parameter, and
    // the function is not applicable when the literal cannot have that type. The call
    // reports the literal as a value of another type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func pair<T>(a: T, b: T) -> T { return a; } func f(k: Bool) { let x = pair(1, k); }",
        "30019");

    // The type that is expected of the call decides a generic argument that the
    // arguments leave to their default types.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func id<T>(a: T) -> T { return a; } func f() -> Float { return id(1); }",
        "(BlockStmt (Return (Call id<Float32> 1)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func id<T>(a: T) -> T { return a; } func g(x: Int64) {} func f() { g(id(id(1))); }",
        "(BlockStmt (ExprStmt (Call g (Call id<Int64> (Call id<Int64> 1)))))");

    // The expected type decides no generic argument that the type of an argument
    // decides, and none that would give a parameter a type that its argument cannot
    // have. The call then has the type that its arguments give it, which is not the
    // expected one.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func id<T>(a: T) -> T { return a; } func f(k: Int) -> Float { return id(k); }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func id<T>(a: T) -> T { return a; } func f() -> Int { return id(1.5); }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func id<T>(a: T) -> T { return a; } func f() -> Bool { return id(1); }",
        "30019");

    // The expected type decides no generic argument for which a constraint of the
    // function does not hold: the call keeps the callee of its defaults, and the report
    // is that its result has another type than the one that is expected.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} extension Int : I {} func make<T : I>(a: T) -> T { return a; } "
        "func f() -> Float { return make(1); }",
        "30019");

    // An argument with an error gives the one diagnostic for its mistake, whether or
    // not the other arguments imply the generic arguments.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func id<T>(a: T) -> T { return a; } func f() { let x = id(nope); }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func pair<T>(a: T, b: T) -> T { return a; } "
        "func f(x: Float) { let y = pair(x, nope); }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T>(a: T, b: Int) -> T { return a; } func h(a: Int) {} func h(a: Float) {} "
        "func f() { let x: Bool = g(1, nope); h(g(1, nope)); }",
        "30015 30015");

    // An argument that waits for a type does not wait at a parameter that takes a
    // place: it has its default type there, so the function has its generic arguments,
    // and the call reports that the argument is no place.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T>(a: inout T) {} func f() { g(1); }",
        "30047");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { 1 += 2; }", "30047");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() { 1++; }", "30047");
}

// The test `callsInferArgumentsOfValueParameters` checks that a call infers the
// generic argument of a value parameter from the types of its arguments.
//
SLANG_UNIT_TEST(callsInferArgumentsOfValueParameters, NoRenderApi)
{
    // The generic argument of a value parameter is the compile-time value that
    // stands in its place in the type of an argument: a constant, or a value
    // parameter of the code around the call.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct V<let N: Int> {} func g<let N: Int>(x: V<N>) -> Int { return N; } "
        "func f(v: V<3>) -> Int { return g(v); }",
        "(BlockStmt (Return (Call g<3> (Read v))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct V<let N: Int> {} func g<let N: Int>(x: V<N>) -> Int { return N; } "
        "func f<let M: Int>(v: V<M>) -> Int { return g(v); }",
        "(BlockStmt (Return (Call g<M> (Read v))))");

    // A call infers the generic arguments of type parameters and of value parameters
    // together, and the result type of the call is the result type of the function
    // at all of them.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct P<T, let N: Int> { var first: T; } "
        "func g<T, let N: Int>(p: P<T, N>) -> P<T, N> { return p; } "
        "func f(p: P<Float, 2>) -> P<Float, 2> { return g(p); }",
        "(BlockStmt (Return (Call g<Float32, 2> (Read p))))");

    // Two arguments that ask one value parameter to be two values make the function
    // not applicable, and so does an argument whose type states another value than
    // the declared type of its parameter does.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} func g<let N: Int>(a: V<N>, b: V<N>) {} "
        "func f(a: V<3>, b: V<4>) { g(a, b); }",
        "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} func g<T>(a: V<3>, b: T) {} "
        "func f(a: V<4>) { g(a, 1); }",
        "39999");

    // A function that states a compile-time value where another states a value
    // parameter is the less general of the two, so it is the better candidate.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct V<let N: Int> {} func g<let N: Int>(x: V<N>) -> Int { return N; } "
        "func g(x: V<3>) -> Int { return 0; } "
        "func f(a: V<3>, b: V<4>) -> Int { return g(a) + g(b); }",
        "(BlockStmt (Return (Call +<Int> (Call g (Read a)) (Call g<4> (Read b)))))");

    // A value parameter that no parameter type mentions gets no generic argument from
    // any argument, so the function is not applicable.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<let N: Int>(a: Int) -> Int { return N; } func f() -> Int { return g(1); }",
        "39999");

    // A stuck call in the declared type of a parameter gives a value parameter no
    // generic argument, because the inference does not invert the operation of the
    // call. Another argument of the call can give the value parameter its generic
    // argument, and the function is then applicable when the stuck call has, at that
    // generic argument, the value that stands at its position in the type of the
    // argument for that parameter: for `b: V<N + 1>` and an argument of the type
    // `V<4>`, `N + 1` must be `4`.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct V<let N: Int> {} func g<let N: Int>(a: V<N>, b: V<N + 1>) {} "
        "func f(a: V<3>, b: V<4>) { g(a, b); }",
        "(BlockStmt (ExprStmt (Call g<3> (Read a) (Read b))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} func g<let N: Int>(a: V<N>, b: V<N + 1>) {} "
        "func f(a: V<3>, b: V<5>) { g(a, b); }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<let N: Int> {} func g<let N: Int>(b: V<N + 1>) {} "
        "func f(b: V<4>) { g(b); }",
        "39999");
}

// The test `callsInferGenericArgumentsThatCalleeLeavesOut` checks a call whose callee
// term states generic arguments for the first declared parameters of a generic function
// only: the checker infers the generic arguments of the other declared parameters from
// the arguments of the call. `checker.md` calls a function that such a callee term
// names *partially specialized*.
//
SLANG_UNIT_TEST(callsInferGenericArgumentsThatCalleeLeavesOut, NoRenderApi)
{
    // The stated arguments are those of the first declared parameters, in their order,
    // and the arguments of the call imply the others. A stated argument can be the
    // argument of a type parameter or of a value parameter, and a member term can state
    // it as a name can.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct P {} func convert<To, From>(value: From, fallback: To) -> To "
        "{ return fallback; } func f(p: P) -> Int { return convert<Int>(p, 3); }",
        "(BlockStmt (Return (Call convert<Int, P> (Read p) 3)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct P {} func third<A, B, C>(a: A, b: B, c: C) -> C { return c; } "
        "func f(p: P, x: Bool) -> Bool { return third<Int, P>(1, p, x); }",
        "(BlockStmt (Return (Call third<Int, P, Bool> 1 (Read p) (Read x))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func fill<let N: Int, T>(value: T) -> Int { return N; } "
        "func f(x: Float) -> Int { return fill<3>(x); }",
        "(BlockStmt (Return (Call fill<3, Float32> (Read x))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "struct B { func m<T, U>(a: T, b: U) -> U { return b; } } "
        "func f(b: B) -> Int { return b.m<Bool>(true, 3); }",
        "(BlockStmt (Return (Call B.m<Bool, Int> (Read b) true 3)))");

    // A stated argument is the generic argument of its parameter, whatever the
    // arguments of the call are: a literal takes the stated type, and an argument of
    // another type makes the function not applicable.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func pick<T, U>(a: T, b: U) -> T { return a; } "
        "func f(x: Bool) -> Float { return pick<Float>(1, x); }",
        "(BlockStmt (Return (Call pick<Float32, Bool> 1 (Read x))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func pick<T, U>(a: T, b: U) -> T { return a; } "
        "func f(x: Bool) { let y = pick<Float>(x, x); }",
        "39999");

    // Inside a generic function, a callee term can name the function at its own generic
    // parameters, and it can state all of them or the first of them. The inference
    // gives each parameter that the term leaves out itself as its generic argument, so
    // the two calls below have one callee.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "func f<T, U>(a: T, b: U) -> Int { return f<T>(a, b) + f<T, U>(a, b); }",
        "(BlockStmt (Return (Call +<Int> (Call f<T, U> (Read a) (Read b)) (Call f<T, "
        "U> (Read a) (Read b)))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f<T, U>(a: T, b: U) -> Int { return f<T>(a, b) + f<T, U>(a, b); }",
        "");

    // The checker tests the constraints of the function once each declared parameter
    // has its generic argument. When a constraint on a parameter with a stated argument
    // does not hold, the function is not applicable.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S : I {} struct P {} func m<A : I, B>(a: A, b: B) {} "
        "func f(s: S, p: P) { m<S>(s, p); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S : I {} struct P {} func m<A : I, B>(a: A, b: B) {} "
        "func f(p: P) { m<P>(p, p); }",
        "38021");

    // The function is not applicable when some declared parameter gets no generic
    // argument, either from the callee term or from the arguments of the call. A
    // parameter that states a default value is the exception, and the checker does not
    // support a call that leaves a generic parameter to its default value yet.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func only<T, U>(a: T) {} func f() { only<Int>(1); }",
        "39999");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func d<T, U = Int>(a: T) {} func f() { d<Int>(1); }",
        "a call that leaves a generic parameter to its default value"));

    // A function that declares fewer generic parameters than the callee term states
    // generic arguments is no candidate, and the checker reports a stated generic
    // argument that its generic parameter does not accept as it does for a function
    // that has all its generic arguments.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func pick<T, U>(a: T, b: U) {} func f() { pick<Int, Int, Int>(1, 2); }",
        "30438");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func pick<T, U>(a: T, b: U) {} func f() { pick<3>(1, 2); }",
        "30060");

    // Only a call gives a partially specialized function its other generic arguments,
    // and a function is no value yet.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "func pick<T, U>(a: T, b: U) {} func f() { let g = pick<Int>; }",
        "a function that is used as a value"));

    // Several functions can be applicable. The checker compares them as the callee term
    // names them: a function that has all its generic arguments is less general than a
    // partially specialized one that takes an argument of any type at the same
    // position, and a constraint makes a partially specialized function less general.
    // Each check states result types that only the less general function fits.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct P {} func g<T>(a: T, b: P) -> Bool { return true; } "
        "func g<T, U>(a: T, b: U) -> Int { return 1; } "
        "func f(p: P) -> Bool { return g<Int>(1, p); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S : I {} func g<T, U>(a: T, b: U) -> Int { return 1; } "
        "func g<T, U : I>(a: T, b: U) -> Bool { return true; } "
        "func f(s: S) -> Bool { return g<Int>(1, s); }",
        "");

    // A constraint that a `where` clause states makes a partially specialized function
    // less general as well, whether it is about a parameter that the callee term leaves
    // out or about an associated type of one.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S : I {} func g<T, U>(a: T, b: U) -> Int { return 1; } "
        "func g<T, U>(a: T, b: U) -> Bool where U : I { return true; } "
        "func f(s: S) -> Bool { return g<Int>(1, s); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface C { associatedtype A; } struct S : I {} "
        "struct K : C { typealias A = S; } func g<T, U>(a: T, b: U) -> Int { return 1; } "
        "func g<T, U : C>(a: T, b: U) -> Bool where U.A : I { return true; } "
        "func f(k: K) -> Bool { return g<Int>(1, k); }",
        "");

    // A constraint counts the same whether a function states it after the name of a
    // generic parameter or in a `where` clause, so neither of two functions that state
    // one constraint in those two ways is less general than the other, whichever of
    // them stands first. A `where` clause still makes its function less general in two
    // cases: its constraint implies the constraint that the other function states, or
    // the other function states no constraint.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S : I {} func g<T : I>(a: T) -> Bool { return true; } "
        "func g<U>(a: U) -> Int where U : I { return 1; } func f(s: S) { let r = g(s); }",
        "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S : I {} func g<U>(a: U) -> Int where U : I { return 1; } "
        "func g<T : I>(a: T) -> Bool { return true; } func f(s: S) { let r = g(s); }",
        "39999");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I {} interface J : I {} struct S : J {} "
        "func g<T : I>(a: T) -> Bool { return true; } "
        "func g<U>(a: U) -> Int where U : J { return 1; } func f(s: S) { let r = g(s); }",
        "(BlockStmt (LocalLet r:Int (Call g<S> (Read s))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I {} struct S : I {} func g<T>(a: T) -> Bool { return true; } "
        "func g<U>(a: U) -> Int where U : I { return 1; } func f(s: S) { let r = g(s); }",
        "(BlockStmt (LocalLet r:Int (Call g<S> (Read s))))");

    // Neither of two partially specialized functions with the same parameter types is
    // less general than the other. That holds as well when one parameter type is an
    // associated type of a stated generic argument, such as `X.Element` at the stated
    // argument `IntBox`, which is `Int`.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func h<T, U>(a: T, b: U) {} func h<A, B>(a: A, b: B) {} "
        "func f() { h<Int>(1, true); }",
        "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface IBox { associatedtype Element; } "
        "struct IntBox : IBox { typealias Element = Int; } "
        "func k<X : IBox, Y>(a: X, b: X.Element, c: Y) {} "
        "func k<Q, Y>(a: Q, b: Int, c: Y) {} "
        "func f(box: IntBox) { k<IntBox>(box, 2, true); }",
        "39999");

    // The checker cannot compare a partially specialized function that has a constraint
    // which mentions both a generic parameter with a stated argument and one without:
    // the constraint holds for some generic arguments of the parameter without a stated
    // argument and not for others.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface IPairs<T> {} struct PairOfInt : IPairs<Int> {} "
        "func m<X, Y : IPairs<X>>(a: X, b: Y) {} func m<X, Y>(a: X, b: Y) {} "
        "func f(p: PairOfInt) { m<Int>(1, p); }",
        "a choice among several applicable functions"));
}

//
// # Conformances
//

// The test `conformancesNameInterfaces` checks the fact `ConformanceTarget` of the
// conformance that a base of a struct gives: the proposition that the struct conforms
// to the interface that the base names, and the diagnostic for a base that names no
// interface.
//
SLANG_UNIT_TEST(conformancesNameInterfaces, NoRenderApi)
{
    // The proposition holds the type of the instances of the struct and the interface.
    // Each base gives a proposition of its own.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I {} interface J {} struct S : I, J {}",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})]) "
        "(Interface name:J parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : J})]) "
        "(Struct name:S members:[(Conformance ConformanceTarget:{S : I}) "
        "(Conformance ConformanceTarget:{S : J})])");

    // A base can name a generic interface at generic arguments, and the generic
    // parameters of the struct are in scope in it. The type of the instances of a
    // generic struct is the struct at its own generic parameters, and that of a
    // nested struct names the struct through the struct around it.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I<T> {} struct S : I<Int> {} struct B<T> : I<T> {}",
        "(Generic name:I parameters:[(GenericTypeParam name:T)] "
        "inner:(Interface parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I<T>})])) "
        "(Struct name:S members:[(Conformance ConformanceTarget:{S : I<Int>})]) "
        "(Generic name:B parameters:[(GenericTypeParam name:T)] "
        "inner:(Struct members:[(Conformance ConformanceTarget:{B<T> : I<T>})]))");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I {} struct W { struct X : I {} }",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})]) "
        "(Struct name:W members:[(Struct name:X members:["
        "(Conformance ConformanceTarget:{W.X : I})])])");

    // A base of a struct is checked against the kind of interfaces, as a constraint is.
    // A base that denotes something other than an interface gets one report, and the
    // fact of its conformance is the error value: a struct, a type of the core module,
    // a constant, a generic interface without generic arguments, a function, and a
    // tuple, whatever its elements are.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct A {} struct B : A {}", "31445");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct A {} struct B : A {}",
        "(Struct name:A) (Struct name:B members:[(Conformance ConformanceTarget:{<error>})])");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct B : Int {}", "31445");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S : 3 {}", "31445");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "interface I<T> {} struct S : I {}", "31445");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() {} struct S : f {}", "31445");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S : (Int, Int) {}", "31445");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "interface I {} struct S : (I, I) {}", "31445");

    // Each base is judged alone, so one base that names no interface leaves the
    // conformance of another base as it is.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct A {} struct S : A, I, Int {}",
        "31445 31445");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I {} struct A {} struct S : A, I {}",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})]) (Struct name:A) "
        "(Struct name:S members:[(Conformance ConformanceTarget:{<error>}) "
        "(Conformance ConformanceTarget:{S : I})])");

    // A base whose term already has a diagnostic gets no second one: a name that no
    // declaration has, and a wrong number of generic arguments.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S : Nope {}", "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I<T> {} struct S : I<Int, Int> {}",
        "30438");

    // A base of a struct can name an interface that states bases. The test
    // `basesOfInterfacesAreRequirements` checks what such a conformance has to
    // provide.
    //
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface B {} interface I : B {} struct S : I, B {}",
        "(Conformance ConformanceTarget:{S : I} Satisfaction:{S.<Conformance>}) "
        "(Conformance ConformanceTarget:{S : B})");
}

// The test `conformancesFindMembersForRequirements` checks the facts of `Satisfaction`
// about a conformance: the member of the struct that satisfies each requirement of
// the interface that is a function, the type that satisfies each associated type, the
// diagnostics for a requirement that the struct does not satisfy, and the report of a
// conformance that the checker cannot judge yet.
//
SLANG_UNIT_TEST(conformancesFindMembersForRequirements, NoRenderApi)
{
    // A function of the struct satisfies a requirement when it has the name of the
    // requirement, is called in the same way, and has the function type of the
    // requirement with the type of the struct in the place of the conforming type.
    // The facts stand in the order of the requirements, whatever the order of the
    // members is.
    //
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface I { func m(a: Int) -> Int; static func s(); } "
        "struct S : I { static func s() {} func m(a: Int) -> Int { return a; } }",
        "(Conformance ConformanceTarget:{S : I} Satisfaction:{S.m} Satisfaction:{S.s})");

    // Among several functions with the name of a requirement, the one with the type
    // of the requirement satisfies it, and the others are not reported.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(a: Int); } struct S : I { func m(a: Float) {} func m(a: Int) {} }",
        "");

    // A requirement of a generic interface is judged at the generic arguments of the
    // base, and the members of a generic struct at the generic parameters of the
    // struct.
    //
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface IBox<T> { func get() -> T; } "
        "struct S : IBox<Int> { func get() -> Int { return 1; } }",
        "(Conformance ConformanceTarget:{S : IBox<Int>} Satisfaction:{S.get})");
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface IBox<T> { func get() -> T; func put(v: T); } "
        "struct S<T> : IBox<T> { var v: T; func get() -> T { return v; } func put(v: T) {} }",
        "(Conformance ConformanceTarget:{S<T> : IBox<T>} Satisfaction:{S<T>.get} "
        "Satisfaction:{S<T>.put})");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface IBox<T> { func get() -> T; } "
        "struct S : IBox<Int> { func get() -> Float { return 1.0; } }",
        "38105");

    // A requirement whose name no member of the struct has is reported, once for each
    // such requirement, and its fact is the error value.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); static func s(); } struct S : I {}",
        "38100 38100");
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface I { func m(); static func s(); } struct S : I {}",
        "(Conformance ConformanceTarget:{S : I} Satisfaction:{<error>} Satisfaction:{<error>})");

    // A struct with members that have the name of a requirement, none of which
    // satisfies it, gets one report: for a function with another parameter type, with
    // another result type, with another passing mode or with another error type, for
    // a function that is called in another way, and for a member that is no function.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(a: Int); } struct S : I { func m(a: Float) {} }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m() -> Int; } struct S : I { func m() -> Float { return 1.0; } }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(a: inout Int); } struct S : I { func m(a: Int) {} }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct E {} interface I { func m() throws E; } struct S : I { func m() {} }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } struct S : I { static func m() {} }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { static func m(); } struct S : I { func m() {} }",
        "38105");

    // The function type of a function says whether the function changes its instance,
    // so a member satisfies a requirement when both state `[mutating]` or neither does.
    // A call through a constraint passes the place of the instance to a requirement
    // that states the attribute.
    //
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface I { [mutating] func m(); } "
        "struct S : I { var x: Int; [mutating] func m() { x = 1; } }",
        "(Conformance ConformanceTarget:{S : I} Satisfaction:{S.m})");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { [mutating] func m(); } struct S : I { func m() {} }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } struct S : I { var x: Int; [mutating] func m() { x = 1; } }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { [mutating] func m(); } func f<T : I>(t: inout T) { t.m(); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { [mutating] func m(); } func f<T : I>(t: T) { t.m(); }",
        "30050");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } struct S : I { var m: Int; }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(a: Int); } struct S : I { func m(a: Float) {} func m(a: Bool) {} }",
        "38105");

    // A function whose type has a diagnostic of its own could be the one that was
    // meant to satisfy the requirement, and a requirement whose type has one cannot
    // be judged, so neither gets a second diagnostic.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(a: Int); } struct S : I { func m(a: Nope) {} }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(a: Nope); } struct S : I {}",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(a: Int); } struct S : I { static func m(a: Nope) {} }",
        "30015");

    // One report stands for the requirements of an interface that share a name. A
    // struct without a member of the name gets one report for all of them. Among
    // members of the name, the report points at the first that satisfies no
    // requirement of the name, and not at one that satisfies another of them.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(a: Int); func m(a: Float); } struct S : I {}",
        "38100");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(a: Int); func m(a: Float); } "
        "struct S : I { func m(a: Int) {} func m(a: Bool) {} }",
        "38105");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I { func m(a: Int); func m(a: Float); }\n"
        "struct S : I { func m(a: Int) {}\n"
        "func m(a: Bool) {} }",
        "| func m(a: Bool) {} }"));

    // The checker judges some kinds of requirement, which `doesCheckerJudgeRequirement`
    // lists, and no other requirement yet. It reports a conformance to an interface
    // with other requirements once, however many of them the interface has, and still
    // judges the requirements that it can.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} "
        "interface I { associatedtype A where A : J; property p: Int { get; } func m(); } "
        "struct S : I { func m() {} }",
        "31431");
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface J {} "
        "interface I { associatedtype A where A : J; property p: Int { get; } func m(); } "
        "struct S : I { func m() {} }",
        "(Conformance ConformanceTarget:{S : I} Satisfaction:{<error>} Satisfaction:{<error>} "
        "Satisfaction:{S.m})");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func g<T>(a: T); } struct S : I { func g<T>(a: T) {} }",
        "31431");

    // A struct satisfies an associated type with a member that has the name of the
    // associated type and is a type without generic parameters. The fact of
    // `Satisfaction` about the associated type is the type: the type that a type alias
    // names, or the reference to a struct or to an enum of the struct. The required
    // type of a function that names the associated type has that type in its place,
    // so a function of the struct with another type does not match.
    //
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface I { associatedtype A; func m() -> A; } "
        "struct S : I { typealias A = (Int, Bool); "
        "func m() -> (Int, Bool) { return (1, true); } }",
        "(Conformance ConformanceTarget:{S : I} Satisfaction:{(Int, Bool)} "
        "Satisfaction:{S.m})");
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface I { associatedtype A; func m(a: A); } "
        "struct S : I { struct A {} func m(a: A) {} }",
        "(Conformance ConformanceTarget:{S : I} Satisfaction:{S.A} Satisfaction:{S.m})");
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface I { associatedtype A; func m(a: A); } "
        "struct S : I { enum A { x } func m(a: A) {} }",
        "(Conformance ConformanceTarget:{S : I} Satisfaction:{S.A} Satisfaction:{S.m})");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; func m() -> A; } "
        "struct S : I { typealias A = Int; func m() -> Float { return 1.0; } }",
        "38105");

    // The type that satisfies the associated type of a generic struct can name the
    // generic parameters of the struct.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; func m() -> A; } "
        "struct S<X> : I { typealias A = X; var x: X; func m() -> X { return x; } }",
        "");

    // A struct without a member of the name lacks the associated type, and a member
    // of the name that is no type without generic parameters does not match it: a
    // field, and a generic type alias. A function whose required type names an
    // associated type that the struct lacks gets no report of its own.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; func m() -> A; } "
        "struct S : I { func m() -> Int { return 1; } }",
        "38100");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; } struct S : I { var A: Int; }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; } struct S : I { typealias A<X> = Int; }",
        "38105");

    // The required type of a function can also name such an associated type inside a
    // generic argument, and the function gets no report of its own then either.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<X> {} interface I { associatedtype A; func m() -> V<A>; } "
        "struct S : I { func m() -> V<Int> { return this.m(); } }",
        "38100");

    // One report stands for an associated type and another requirement with its name,
    // which only an interface with a redeclaration has.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; func A(); } struct S : I {}",
        "30200 38100");

    // A type alias whose type has a diagnostic of its own gets no second one.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; func m() -> A; } "
        "struct S : I { typealias A = Nope; func m() -> Int { return 1; } }",
        "30015");

    // Two more conformances are reported as not supported: one whose struct has a
    // generic function with the name of a requirement and no other function that
    // satisfies it, and one that needs the body of a function of the interface,
    // because the struct has no function of its own for the requirement. A generic
    // function that is called in another way than the requirement could not satisfy
    // it at any generic arguments, and is reported as a member that does not match.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(a: Int); } struct S : I { func m<T>(a: T) {} }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(a: Int); } struct S : I { static func m<T>(a: T) {} }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { static func d() {} } struct S : I {}",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { static func d() {} } struct S : I { static func d() {} }",
        "");

    // The report of a conformance that needs the body of a function of the
    // interface names that function, so two such functions give two reports that
    // differ.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I { static func d() {} static func e() {} } struct S : I {}",
        "a conformance that uses the body of the function 'e' of an interface"));
}

// The test `constraintsGiveMembersToTypeParameters` checks the witness parameter that
// stands for the constraint of a generic type parameter: its proposition, the
// diagnostic for a constraint that names no interface, and the calls of the functions
// that the interface requires, on a value of the type parameter and on the type
// parameter itself, and the associated types of the type parameter. It also checks
// what a name inside an interface that finds a requirement of the interface denotes,
// and the report of each other term that names a requirement without a witness.
//
SLANG_UNIT_TEST(constraintsGiveMembersToTypeParameters, NoRenderApi)
{
    // The fact of `Signature` about a witness parameter is the proposition that the
    // type parameter conforms to the interface of the constraint, which can name
    // another generic parameter of the declaration.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface J<E> {} func f<E, B : J<E>>() {}",
        "(Generic name:J parameters:[(GenericTypeParam name:E)] "
        "inner:(Interface parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : J<E>})])) "
        "(Generic name:f parameters:[(GenericTypeParam name:E) (GenericTypeParam name:B) "
        "(WitnessParam Signature:{B : J<E>})] inner:(Func Signature:{() -> ()} "
        "Body:{(BlockStmt)}))");

    // The type of the instances of a generic struct with a constraint is written with
    // the generic arguments that the source text writes, without the witness.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I {} struct V<T : I> { var x: T; }",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})]) "
        "(Generic name:V parameters:[(GenericTypeParam name:T) (WitnessParam Signature:{T : I})] "
        "inner:(Struct members:[(Field name:x Signature:{T})]))");

    // A constraint that names something other than an interface is reported, and its
    // proposition is the error value: a struct, and a generic interface without
    // generic arguments. A constraint whose term has a diagnostic of its own gets no
    // second one.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct A {} func f<T : A>() {}", "31445");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J<E> {} func f<T : J>() {}",
        "31445");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f<T : Nope>() {}", "30015");

    // No tuple is an interface, so a tuple as a constraint gets one report, whatever
    // its elements are.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A {} interface B {} func f<T>(x: T) where T : (A, B) {}",
        "31445");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f<T : (Int, Int)>() {}", "31445");

    // A value of a generic type parameter has the functions that the interface of the
    // constraint requires, and a call of one names the requirement through the
    // witness parameter. The type of the requirement there has the type parameter in
    // the place of the conforming type, so the value is the instance of the call.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I { func m(a: Int) -> Int; } func f<T : I>(a: T) -> Int { return a.m(2); }",
        "(BlockStmt (Return (Call T.m (Read a) 2)))");

    // A `static` function of the interface is called through the type parameter.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I { static func s() -> Int; } func f<T : I>(a: T) -> Int { return T.s(); }",
        "(BlockStmt (Return (Call T.s)))");

    // Several requirements with one name are the candidates of a call, and the
    // generic arguments of a generic interface give a requirement its type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I { func two(a: Int); func two(a: Float); } "
        "func f<T : I>(a: T) { a.two(1.5); }",
        "(BlockStmt (ExprStmt (Call T.two (Read a) 1.5)))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface IBox<E> { func get() -> E; } "
        "func f<E, B : IBox<E>>(b: B) -> E { return b.get(); }",
        "(BlockStmt (Return (Call B.get (Read b))))");

    // The constraint of a generic struct gives the members to a field of the type
    // parameter as well.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(a: Int) -> Int; } "
        "struct V<T : I> { var x: T; func get() -> Int { return x.m(1); } }",
        "");

    // A type parameter has no member that its constraint does not give it, and a
    // type parameter without a constraint has none at all.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } func f<T : I>(a: T) { a.nope(); }",
        "30027");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } func f<T : I, U>(a: T, b: U) { b.m(); }",
        "30027");

    // A call through a witness is checked as any other call: its arguments must fit
    // the requirement, and a function that is called on an instance needs one.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } func f<T : I>(a: T) { a.m(1); }",
        "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } func f<T : I>(a: T) { T.m(); }",
        "31434");

    // An associated type of the interface is a member of the type parameter as well,
    // which a type term names through the type parameter. The type of a requirement
    // that names the associated type has the associated type of the type parameter in
    // its place.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I { associatedtype A; func m() -> A; } "
        "func f<T : I>(a: T) -> T.A { let x: T.A = a.m(); return x; }",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})] members:["
        "(AssociatedType name:A) (Func name:m Signature:{(This) -> A})]) "
        "(Generic name:f parameters:[(GenericTypeParam name:T) (WitnessParam Signature:{T : I})] "
        "inner:(Func Signature:{(T) -> T.A} Body:{(BlockStmt "
        "(LocalLet x:T.A (Call T.m (Read a))) (Return (Read x)))} "
        "parameters:[(Param name:a Signature:{T})]))");

    // The associated types of two type parameters are two types, and an associated
    // type without a constraint has no members.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; func m() -> A; func n(a: A); } "
        "func f<T : I, U : I>(t: T, u: U) { t.n(t.m()); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; func m() -> A; func n(a: A); } "
        "func f<T : I, U : I>(t: T, u: U) { t.n(u.m()); }",
        "30019");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; func m() -> A; } "
        "func f<T : I>(a: T) { a.m().nope(); }",
        "30027");

    // A function of the interface that a type term names through the type parameter
    // is no type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } func f<T : I>(a: T.m) {}",
        "30060");

    // A term reaches, through a witness, a requirement with a name that the checker
    // judges. The checker reports a term that names any other requirement as not
    // supported: a generic function, a property, and an associated type that states a
    // `where` clause.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func g<U>(a: U); } func f<T : I>(a: T) { a.g(1); }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { property p: Int { get; } } func f<T : I>(a: T) { let x = a.p; }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface I { associatedtype A where A : J; } "
        "func f<T : I>(a: T.A) {}",
        "31431");

    // A member access on a type parameter whose constraint has a diagnostic gets no
    // second one.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f<T : Nope>(a: T) { a.m(); }", "30015");

    // What a term that names a requirement denotes depends on the conforming type,
    // so the checker does not support a term that names one without a witness:
    // through the interface, in an expression and in a type, and by its name inside
    // the interface, in an expression.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { static func s() -> Int; } func f() -> Int { return I.s(); }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { static func s() -> Int; } @Global var g: I.s;",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { static func a() -> Int; static func b() -> Int { return a(); } }",
        "31431");

    // A type term inside the interface names an associated type of the interface
    // through the self witness of the interface, and the dump writes such a reference
    // as the name of the requirement alone. The checker reports as not supported the
    // name of a function of the interface, in a type term as in an expression, and the
    // name of an associated type that has a `where` clause.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I { associatedtype A; func m(a: A) -> A; }",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})] members:["
        "(AssociatedType name:A) (Func name:m Signature:{(This, A) -> A} "
        "parameters:[(Param name:a Signature:{A})])])");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func a(); func b() -> a; }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface I { associatedtype A where A : J; func m() -> A; }",
        "31431");
}

// The test `genericArgumentsTakeWitnesses` checks the witness that a reference to a
// generic declaration with a constraint states for the constraint: where the checker
// finds it for stated and for inferred generic arguments, what the checker reports
// when a type has none, and which type an associated type is at a witness.
//
SLANG_UNIT_TEST(genericArgumentsTakeWitnesses, NoRenderApi)
{
    // A struct has a witness for the interface of each of its bases, so it can be the
    // argument of a type parameter whose constraint names that interface, whether a
    // term states the argument or the arguments of a call imply it. The dump writes
    // the generic arguments that the source text writes, without the witness.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I { func m() -> Int; } struct S : I { func m() -> Int { return 1; } } "
        "func g<T: I>(a: T) -> Int { return a.m(); } "
        "func f(s: S) -> Int { return g<S>(s) + g(s); }",
        "(BlockStmt (Return (Call +<Int> (Call g<S> (Read s)) (Call g<S> (Read s)))))");

    // A generic struct has the witness at each choice of its generic arguments.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I { func m() -> Int; } struct Box<T> : I { func m() -> Int { return 1; } } "
        "func g<T: I>(a: T) -> Int { return a.m(); } "
        "func f(b: Box<Int>) -> Int { return g(b); }",
        "(BlockStmt (Return (Call g<Box<Int>> (Read b))))");

    // A type parameter has the witness parameter of its own constraint as its
    // witness, so a generic declaration can pass its type parameter on.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m() -> Int; } func g<T: I>(a: T) -> Int { return a.m(); } "
        "func f<T: I>(a: T) -> Int { return g<T>(a) + g(a); }",
        "");

    // A generic type with a constraint takes a witness too, in a type that a term
    // states and in the declared type of a parameter from which a call infers.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I {} struct S : I {} struct V<T: I> { var x: T; } "
        "func k<T: I>(v: V<T>) {} func f(v: V<S>) { k(v); k<S>(v); }",
        "(BlockStmt (ExprStmt (Call k<S> (Read v))) (ExprStmt (Call k<S> (Read v))))");

    // At a witness that is a conformance of a struct, an associated type is the type
    // with which the struct satisfies it. The result of a call and the type of a field
    // are therefore that type, at the generic arguments of a generic struct.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I { associatedtype A; func m() -> A; } "
        "struct S : I { typealias A = Int; func m() -> Int { return 1; } } "
        "func g<T: I>(a: T) -> T.A { return a.m(); } "
        "func f(s: S) -> Int { return g(s) + g<S>(s); }",
        "(BlockStmt (Return (Call +<Int> (Call g<S> (Read s)) (Call g<S> (Read s)))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; func m() -> A; } "
        "struct S<X> : I { typealias A = (X, X); var x: X; func m() -> (X, X) { return (x, x); } } "
        "func g<T: I>(a: T) -> T.A { return a.m(); } "
        "func f(s: S<Float>) -> (Float, Float) { return g(s); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; } struct S : I { typealias A = Int; } "
        "struct V<T: I> { var x: T.A; } func f(v: V<S>) -> Int { return v.x; }",
        "");

    // At a witness that is a witness parameter, an associated type is the associated
    // type of the type parameter of that witness parameter.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; func m() -> A; } "
        "func g<T: I>(a: T) -> T.A { return a.m(); } "
        "func f<U: I>(u: U) -> U.A { return g(u); }",
        "");

    // A parameter whose type is an associated type of a type parameter of its function
    // gives the inference no type, and takes an argument of the type that the
    // associated type is at the witness that the checker finds.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; } struct S : I { typealias A = Int; } "
        "func g<T: I>(a: T, b: T.A) {} func f(s: S) { g(s, 1); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; } struct S : I { typealias A = Int; } "
        "func g<T: I>(a: T, b: T.A) {} func f(s: S) { g(s, true); }",
        "30019");

    // An associated type through a witness parameter of a declaration around the
    // function is settled by the reference to the function, so the inference compares
    // the type of an argument with the type that the associated type is there.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; } struct S : I { typealias A = Int; } "
        "struct V<T: I> { static func k<U>(a: T.A, b: U) {} } "
        "func f(i: Int) { V<S>.k(i, true); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; } struct S : I { typealias A = Int; } "
        "struct V<T: I> { static func k<U>(a: T.A, b: U) {} } "
        "func f(x: Bool) { V<S>.k(x, true); }",
        "39999");

    // A type argument that a term states must conform to the interface of the
    // constraint. A struct without the base does not, a type of the core module does
    // not, and neither does a type parameter whose constraint names another
    // interface.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct N {} func g<T: I>(a: T) {} func f(n: N) { g<N>(n); }",
        "38021");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct V<T: I> {} @Global var g: V<Int>;",
        "38021");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface J {} func g<T: I>(a: T) {} func f<T: J>(a: T) { g<T>(a); }",
        "38021");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I {} struct N {} func g<T: I>(a: T) {} func f(n: N) { g<N>(n); }",
        "type argument `N` for generic parameter `T` does not conform to interface `I`"));

    // A function whose constraint does not hold for the types that the arguments of a
    // call imply is not applicable to the call.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct N {} func g<T: I>(a: T) {} func f(n: N) { g(n); }",
        "38021");

    // A call can then choose another function of the name. Generic arguments after
    // the name leave a function whose constraint does not hold for them out of the
    // candidates of the call, and without generic arguments such a function is a
    // candidate that is not applicable.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct N {} func g<T: I>(a: T) -> Int { return 1; } "
        "func g<T>(a: T) -> Float { return 1.5; } "
        "func f(n: N) -> Float { return g<N>(n) + g(n); }",
        "");

    // A base or a constraint with a diagnostic of its own keeps the checker from
    // telling whether a type conforms, and gets no second diagnostic.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S : Nope {} interface I {} func g<T: I>(a: T) {} func f(s: S) { g<S>(s); }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S : Nope {} interface I {} func g<T: I>(a: T) {} func f(s: S) { g(s); }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T: Nope>(a: T) {} func f() { g<Int>(1); }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func g<T: Nope>(a: T) {} func f() { g(1); }",
        "30015");

    // A struct that does not satisfy an associated type, or a conformance requirement
    // of one, has a diagnostic of its own as well. A constraint or a declared type
    // that names the associated type at that struct is then an error, and a call
    // that needs it gets no second diagnostic.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J<E> {} interface I { associatedtype A; } struct S : I {} "
        "struct X : J<Int> {} func g<T : I, U : J<T.A>>(t: T, u: U) {} "
        "func f(s: S, x: X) { g(s, x); }",
        "38100");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface I { associatedtype A : J; } struct V<W : J> {} "
        "struct S : I { typealias A = Int; } func g<T : I>(t: T) -> V<T.A> { return g(t); } "
        "func f(s: S) { g(s); }",
        "38105");

    // A constraint can mention the witness of another constraint of its declaration:
    // here `V<T>` in the constraint of `U` holds the witness that `T` conforms to
    // `I`. The checker finds the witness of the constraint of `T` first, in whatever
    // order the clause states the two, for stated and for inferred arguments.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct V<T: I> {} interface J<E> {} struct S : I {} "
        "struct K : J<V<S>> {} func g<T: I, U: J<V<T>>>(t: T, u: U) {} "
        "func f(s: S, k: K) { g<S, K>(s, k); g(s, k); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct V<T: I> {} interface J<E> {} struct S : I {} "
        "struct K : J<V<S>> {} func g<U: J<V<T>>, T: I>(u: U, t: T) {} "
        "func f(s: S, k: K) { g<K, S>(k, s); g(k, s); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface J<E: I> {} struct S : I {} struct K : J<S> {} "
        "func g<T: I, U: J<T>>(t: T, u: U) {} func f(s: S, k: K) { g<S, K>(s, k); g(s, k); }",
        "");

    // A constraint makes a candidate less general: of two applicable functions, a
    // call chooses the one with the constraint, which here returns the `Int` that
    // the function `f` returns.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S : I {} func g<T: I>(a: T) -> Int { return 1; } "
        "func g<U>(a: U) -> Float { return 1.5; } func f(s: S) -> Int { return g(s); }",
        "");

    // The checker cannot always tell which of two applicable candidates is less
    // general. Here it cannot tell whether `Box<U>` conforms to `IBox<Int>`, because
    // a base of `Box` has an error, so the call is an error term without a report of
    // its own.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface IBox<E> {} struct Box<T> : IBox<T>, Nope {} func g<T: IBox<Int>>(a: T) {} "
        "func g<U>(a: Box<U>) {} func f(b: Box<Int>) { g(b); }",
        "30015");

    // The checker does not read every statement that a type conforms to an
    // interface. Where it finds no witness and such a statement could give one, it
    // reports the term as not supported, and does not say that the constraint does
    // not hold. The checker reports the term in that way inside a declaration with a
    // `where` clause that has no witness parameter, which is a clause that it does not
    // read.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} func g<T: I>(a: T) {} "
        "struct H<T> { func f(a: T) where T : I { g<T>(a); } }",
        "31431");

    // Such a statement also keeps the checker from telling which of two applicable
    // candidates is less general, and it then reports the call as not supported.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} func g<T: I>(a: T) {} func g<U>(a: U) {} "
        "struct H<T> { func f(a: T) where T : I { g(a); } }",
        "31431");
}

// The test `basesOfInterfacesAreRequirements` checks the conformance requirement
// that each base of an interface states:
//
// - Its proposition, and the report for interfaces that are bases of one another
// - The members and the witnesses that it gives a type that conforms to the
//   interface, by way of one base or of several
// - The witness with which a struct satisfies it: a conformance that the struct
//   states, or an implied witness for a base that the struct does not state itself
// - The facts and the reports about the implied conformances of a struct, and the
//   first witness of a proposition that several of its bases imply
// - The names of the requirements of a base inside the interface
//
SLANG_UNIT_TEST(basesOfInterfacesAreRequirements, NoRenderApi)
{
    // A base of an interface states a conformance requirement, which is a
    // requirement of the interface that stands before its members. Its proposition
    // says that the conforming type of the interface conforms to the interface of
    // the base.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface B {} interface I : B { func m(); }",
        "(Interface name:B parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : B})]) "
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})] "
        "members:[(ConformanceRequirement Signature:{This : B}) "
        "(Func name:m Signature:{(This) -> ()})])");

    // A base that names no interface is reported, and a base whose term has a
    // diagnostic of its own gets no second one.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct X {} interface I : X {}", "31445");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "interface I : Nope {}", "30015");

    // The bases clause stands before the body of the interface, so a base can name
    // a generic parameter of the interface, and it cannot name a member of the
    // interface.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface J<T> { func get() -> T; } interface I<T> : J<T> {} "
        "func f<X : I<Int>>(x: X) -> Int { return x.get(); }",
        "(BlockStmt (Return (Call X.get (Read x))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J<T> {} interface I : J<E> { associatedtype E; }",
        "30015");

    // An interface cannot be a base of itself, directly or by way of another
    // interface, and the checker reports the base that needs itself.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "interface I : I {}", "31430");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface A : B {} interface B : A {}",
        "what a base of interface 'A' states depends on itself"));

    // A generic interface can be a base of itself at other generic arguments, so
    // that each step along its bases reaches another interface type. The checker
    // reports the base once, and a search for a witness or for a member of a type
    // that conforms to the interface ends.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct W<T> {} interface I<T> : I<W<T>> { func m() -> Int; } "
        "func f<T : I<Int>>(x: T) -> Int { return x.m(); }",
        "31430");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct W<T> {} interface I<T> : I<W<T>> { associatedtype A; func n(a: This.A); }",
        "31430");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct W<T> {} interface I<T> : J<W<T>> {} interface J<T> : I<W<T>> {} "
        "struct R<T> where T : J<Int> { var t: T; }",
        "31430");

    // The generic arguments of a base can need a conformance to an interface that
    // states the base's interface as its own base, and no interface is then a base
    // of itself, in whichever order the interfaces stand.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface Q {} interface X<E> {} struct V<U : Q> {} "
        "interface A<T : B> : X<V<T>> {} interface B : A<Z>, Q {} "
        "struct Z : B, A<Z>, X<V<Z>>, Q {}",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface Q {} interface X<E> {} struct V<U : Q> {} "
        "interface B : A<Z>, Q {} interface A<T : B> : X<V<T>> {} "
        "struct Z : B, A<Z>, X<V<Z>>, Q {}",
        "");

    // A type parameter has the requirements of each base of the interface of its
    // constraint, and of the bases of those, through the conformance requirement of
    // the base through its own witness. The dump names such a requirement as a
    // member of the type parameter.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface A { func a() -> Int; } interface B : A { func b() -> Int; } "
        "interface C : B { func c() -> Int; } "
        "func f<T : C>(x: T) -> Int { return x.a() + x.b() + x.c(); }",
        "(BlockStmt (Return (Call +<Int> (Call +<Int> (Call T.a (Read x)) (Call T.b "
        "(Read x))) (Call T.c (Read x)))))");

    // The witness of a base is a witness like any other: a generic function whose
    // constraint names the base takes it, for stated and for inferred generic
    // arguments.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface A { func a() -> Int; } interface B : A {} "
        "func g<U : A>(u: U) -> Int { return u.a(); } "
        "func f<T : B>(x: T) -> Int { return g<T>(x) + g(x); }",
        "(BlockStmt (Return (Call +<Int> (Call g<T> (Read x)) (Call g<T> (Read x)))))");

    // Two witnesses of a type can lead to one base. The members that the type has
    // through the base are then the same by way of either, and the name of one is
    // not a name that two interfaces require.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A { func a() -> Int; } interface B : A {} interface C : A {} "
        "func f<T : B>(x: T) -> Int where T : C { return x.a(); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A { func a() -> Int; } interface B : A {} "
        "func f<T : B>(x: T) -> Int where T : A { return x.a(); }",
        "");

    // An associated type of a base is a member of the type parameter as well, and a
    // `where` clause can be about it.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface A { associatedtype E; func first() -> E; } interface B : A {} "
        "interface K { func k() -> Int; } "
        "func f<T : B>(x: T) -> Int where T.E : K { return x.first().k(); }",
        "(BlockStmt (Return (Call T.E.k (Call T.first (Read x)))))");

    // A struct that conforms to an interface with a base has to conform to the base,
    // and the witness of that satisfies the conformance requirement of the base. For
    // a base that the struct states itself, that witness is the conformance that the
    // struct states.
    //
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface A { func a() -> Int; } interface B : A { func b() -> Int; } "
        "struct S : B, A { func a() -> Int { return 1; } func b() -> Int { return 2; } }",
        "(Conformance ConformanceTarget:{S : B} Satisfaction:{S.<Conformance>} "
        "Satisfaction:{S.b}) (Conformance ConformanceTarget:{S : A} Satisfaction:{S.a})");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface A { func a() -> Int; } interface B : A {} "
        "struct S : B, A { func a() -> Int { return 1; } } "
        "func g<T : B>(x: T) -> Int { return x.a(); } func f(s: S) -> Int { return g(s); }",
        "(BlockStmt (Return (Call g<S> (Read s))))");

    // A struct conforms to a base that it does not state itself by implication. The
    // fact about the conformance requirement of such a base is an implied witness,
    // which the dump writes as the requirement through the struct, and the facts
    // about the requirements of the interface of the base follow it directly.
    //
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface A { func a() -> Int; } interface B : A { func b() -> Int; } "
        "struct S : B { func a() -> Int { return 1; } func b() -> Int { return 2; } }",
        "(Conformance ConformanceTarget:{S : B} Satisfaction:{S.<ConformanceRequirement>} "
        "Satisfaction:{S.a} Satisfaction:{S.b})");

    // A base of a base is implied in turn, and two bases that reach one interface
    // share the first witness of that interface. The facts below are, in order:
    //
    // - The implied witness that `S` conforms to `B`, for the first base of `D`
    // - The implied witness that `S` conforms to `A` through it, for the base of `B`
    // - What satisfies `a`
    // - The implied witness that `S` conforms to `C`, for the second base of `D`
    // - The witness that `S` conforms to `A`, for the base of `C`, which is the
    //   implied witness through `B` again
    //
    // The last fact introduces no implied witness, so the requirement `a` has one
    // fact.
    //
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface A { func a() -> Int; } interface B : A {} interface C : A {} "
        "interface D : B, C {} struct S : D { func a() -> Int { return 1; } }",
        "(Conformance ConformanceTarget:{S : D} Satisfaction:{S.<ConformanceRequirement>} "
        "Satisfaction:{S.<ConformanceRequirement>} Satisfaction:{S.a} "
        "Satisfaction:{S.<ConformanceRequirement>} Satisfaction:{S.<ConformanceRequirement>})");

    // A conformance that the struct states comes before an implied one, wherever it
    // stands among the bases.
    //
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface A { func a() -> Int; } interface B : A {} interface C : B {} "
        "struct S : C, B { func a() -> Int { return 1; } }",
        "(Conformance ConformanceTarget:{S : C} Satisfaction:{S.<Conformance>}) "
        "(Conformance ConformanceTarget:{S : B} Satisfaction:{S.<ConformanceRequirement>} "
        "Satisfaction:{S.a})");

    // A use that needs the struct to conform to a base that it does not state finds
    // the implied witness.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A { func a() -> Int; } interface B : A {} interface C : B {} "
        "struct S : C, B { func a() -> Int { return 1; } } "
        "func g<T : A>(x: T) -> Int { return x.a(); } struct V<T : A> {} "
        "func f(s: S, v: V<S>) -> Int { return g(s) + g<S>(s); }",
        "");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface A { associatedtype E; func a() -> E; } interface B : A {} "
        "struct S<T> : B { typealias E = T; var t: T; func a() -> T { return t; } } "
        "func g<T : A>(x: T) -> T.E { return x.a(); } "
        "func f(s: S<Bool>) -> Bool { return g(s); }",
        "(BlockStmt (Return (Call g<S<Bool>> (Read s))))");

    // A base of an interface can state generic arguments that depend on the generic
    // parameters of the interface, and the proposition of the implied witness is
    // then at the generic arguments that the struct gives the interface.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I<T> { func get() -> T; } interface J<T> : I<T> {} "
        "struct S : J<Int> { func get() -> Int { return 1; } } "
        "func g<T, X : I<T>>(x: X) -> T { return x.get(); } "
        "func f(s: S) -> Int { return g<Int, S>(s); }",
        "");

    // Two bases of a generic struct can imply two propositions inside the struct and
    // one proposition at some generic arguments. The type `V<S<Int>>` holds the first
    // witness of that proposition, whether the source text states the type or a
    // substitution gives it.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I<T> {} interface J<T> : I<T> {} interface K : I<Int> {} "
        "struct S<T> : J<T>, K {} struct V<A : I<Int>> {} struct H<A : K> { var v: V<A>; } "
        "func f(x: H<S<Int>>) -> V<S<Int>> { return x.v; }",
        "");

    // The declared type of a parameter can hold an implied witness, which the
    // inference of generic arguments lets agree with the witness in the type of the
    // argument.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I {} interface K : I {} struct S : K {} struct V<T : I> {} "
        "func g<U>(v: V<S>, u: U) {} func f(v: V<S>) { g(v, 1); }",
        "(BlockStmt (ExprStmt (Call g<Int> (Read v) 1)))");

    // A base with an error could be what implies a conformance, so a use that needs
    // the conformance gets no report of its own, and neither does one whose only
    // witness would come from bases that depend on themselves.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A {} interface B : Undefined {} struct S : B {} struct V<T : A> {} "
        "func f(v: V<S>) {}",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A : B {} interface B : A {} struct S : A {} "
        "func g<T : B>(t: T) {} func f(s: S) { g(s); }",
        "31430");

    // A struct that lacks a member for a requirement of an implied conformance gets
    // one report, at the base that it states, however many bases imply the
    // conformance.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A { func a() -> Int; } interface B : A {} interface C : A {} "
        "struct S : B, C {}",
        "38100");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A { func a() -> Int; } interface B : A {} interface C : A {} "
        "struct S : B, C { func a() -> Bool { return true; } }",
        "38105");

    // An interface and its base can each require a member of one name, and a struct
    // that lacks the member, or whose member fits neither requirement, gets one
    // report for the two.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A { func a() -> Int; } interface B : A { func a() -> Int; } struct S : B {}",
        "38100");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A { func a() -> Int; } interface B : A { func a() -> Int; } "
        "struct S : B { func a() -> Bool { return true; } }",
        "38105");

    // A declaration of an interface names a requirement of a base by its name
    // alone, as it names a requirement of the interface itself. That requirement is
    // nearer to the name than a declaration around the interface, so `E` below is
    // the associated type and not the struct.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A { associatedtype E; } interface B : A { func m() -> E; }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct E {} interface A { associatedtype E; } interface B : A { func m() -> E; } "
        "func f<T : B>(t: T) -> T.E { return t.m(); }",
        "");

    // A name that neither a declaration around it nor a base of the interface has
    // is undefined, with and without bases.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A {} interface B : A { func m() -> E; }",
        "30015");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "interface B { func m() -> E; }", "30015");

    // The checker does not reach a requirement from an expression inside an
    // interface yet, whether the interface or a base of it states the requirement.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A { func a() -> Int; } interface B : A { func d(x: Int = a()); }",
        "31431");

    // A term that stands before the body of the interface, in its generic
    // parameters, its bases or its `where` clauses, cannot name a requirement of a
    // base, so the checker reports a name that the lookup does not find there as
    // undefined.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A {} interface B<T> : Nope { func m(); }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A {} interface B<T : Nope> : A { func m(); }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface A {} interface B<T> : A where T : Nope { func m(); }",
        "30015");
}

// The test `oneWitnessProvesOneProposition` checks that a type which has two abstract
// witnesses of one proposition has one associated type through them, so that a value
// of that type is a value of it whichever witness a term reaches it through:
//
// - Two bases of one interface that share a base
// - The interfaces of two constraints that share a base
// - A `where` clause of an inner declaration about a type parameter of an outer one
// - A generic type whose arguments hold the witness
//
SLANG_UNIT_TEST(oneWitnessProvesOneProposition, NoRenderApi)
{
    // `D` and `E` both state the base `C`, so a type that conforms to both has two
    // references to the conformance requirement of `C`. The associated type `A` of
    // `C` is one type, so what `make` gives is an argument for `take`.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface C { associatedtype A; } interface D : C { func make() -> This.A; } "
        "interface E : C { func take(a: This.A) -> Int; } interface F : D, E {} "
        "func f<T : F>(t: T) -> Int { return t.take(t.make()); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface C { associatedtype A; } interface D : C { func make() -> This.A; } "
        "interface E : C { func take(a: This.A) -> Int; } "
        "func f<T>(t: T) -> Int where T : D where T : E { return t.take(t.make()); }",
        "");

    // A `where` clause can state a base of the interface of another constraint. A
    // generic function that takes the other constraint alone then takes the same
    // associated type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface C { associatedtype A; } interface D : C {} "
        "func q<T : D>(t: T, a: T.A) -> T.A { return a; } "
        "func p<T>(t: T, a: T.A) -> T.A where T : D where T : C { return q(t, a); }",
        "");

    // The code of an inner declaration sees the witnesses of the code around it
    // before those of its own `where` clauses, so a field of the outer declaration
    // has the type that the inner one names.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface C { associatedtype A; } interface D : C {} "
        "struct H<T : D> { var x: T.A; func f<U>(u: U) -> T.A where T : C { return x; } }",
        "");

    // A generic type holds the witness of each of its constraints among its generic
    // arguments, so `W<T>` is one type only when `T : C` has one witness.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface C { func a() -> Int; } interface D : C {} struct W<T : C> { var t: T; } "
        "func h<T : C>(w: W<T>) -> Int { return w.t.a(); } "
        "func f<T : D>(t: T, w: W<T>) -> Int where T : C { return h(w); } "
        "struct Z<T : D> { var w: W<T>; func g<U>(u: U) -> W<T> where T : C { return w; } }",
        "");
}

// The test `nameThisDenotesTypeOfDeclaration` checks the name `This`:
//
// - The type that it denotes inside a struct, inside an enum and inside an interface
// - The members that the conforming type of an interface has through the self
//   witness of the interface
// - The declarations with the name `This` that take the place of that meaning
// - The report for the name outside a type declaration and outside an extension
//
SLANG_UNIT_TEST(nameThisDenotesTypeOfDeclaration, NoRenderApi)
{
    // Inside a struct, `This` denotes the type of the instances of the struct, in a
    // type term and in an expression. For a generic struct, that is the struct at
    // its own generic parameters.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct S { static func make() -> This { return This.make(); } }",
        "(Struct name:S members:[(Func name:make Signature:{() -> S} "
        "Body:{(BlockStmt (Return (Call S.make)))})])");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "struct B<T> { func m(o: This) -> This { return o; } }",
        "(Generic name:B parameters:[(GenericTypeParam name:T)] inner:(Struct members:["
        "(Func name:m Signature:{(B<T>, B<T>) -> B<T>} Body:{(BlockStmt (Return (Read o)))} "
        "parameters:[(Param name:o Signature:{B<T>})])]))");

    // Inside an enum, it denotes the type of the enum, as it denotes the type of a
    // struct inside the struct.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "enum E { case a; static func m(o: This) -> E { return o; } }",
        "(Enum name:E members:[(EnumCase name:a Signature:{E}) "
        "(Func name:m Signature:{(E) -> E} Body:{(BlockStmt (Return (Read o)))} "
        "parameters:[(Param name:o Signature:{E})])])");

    // Inside an interface, it denotes the conforming type, and a struct satisfies a
    // requirement that names it with a function that names the type of the struct
    // in its place.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I { static func make() -> This; func m(o: This) -> This; }",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})] members:["
        "(Func name:make Signature:{() -> This}) "
        "(Func name:m Signature:{(This, This) -> This} "
        "parameters:[(Param name:o Signature:{This})])])");
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface I { func m(o: This) -> This; } struct S : I { func m(o: S) -> This { return o; "
        "} }",
        "(Conformance ConformanceTarget:{S : I} Satisfaction:{S.m})");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(o: This) -> This; } struct S : I { func m(o: Int) -> S { return "
        "this; } }",
        "38105");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I { static func make() -> This; func m(o: This) -> This; } "
        "func f<T : I>(a: T) -> T { return a.m(T.make()); }",
        "(BlockStmt (Return (Call T.m (Read a) (Call T.make))))");

    // The conforming type conforms to its interface, by the self witness of the
    // interface, so it has the requirements of the interface as members, and those
    // of the bases of the interface.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I { associatedtype A; func m() -> This.A; }",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})] members:["
        "(AssociatedType name:A) (Func name:m Signature:{(This) -> A})])");
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface B { associatedtype A; } interface I : B { func m() -> This.A; } "
        "struct S : I, B { typealias A = Int; func m() -> Int { return 1; } }",
        "(Conformance ConformanceTarget:{S : I} Satisfaction:{S.<Conformance>} "
        "Satisfaction:{S.m}) (Conformance ConformanceTarget:{S : B} Satisfaction:{Int})");

    // The name means the innermost struct, enum, interface or extension around it,
    // whatever declarations around that one have the name.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct This {} struct S { func m() -> This { return this; } }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { struct N { func m() -> This { return this; } } }",
        "");

    // A declaration with the name inside that struct, enum, interface or extension
    // takes the place of this meaning: a generic parameter of a function, a variable of
    // a body, and a member of the declaration itself.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { func m<This>(a: This) -> This { return a; } "
        "func n() -> Int { return m<Int>(1); } }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S {} extension S : I { "
        "func m<This>(a: This) -> This { return a; } func n() -> Int { return m<Int>(1); } }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { func m() -> Int { let This = 1; return This; } }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { struct This {} func m(a: This) -> S.This { return a; } }",
        "");

    // Outside a struct, an enum, an interface and an extension, the name has no meaning
    // of its own, and the lookup decides. The test `extensionsStateConformances` checks
    // the name inside an extension.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f(a: This) {}", "30015");

    // The terms that a declaration states before its body stand outside it: its
    // bases, its generic parameters and its `where` clauses. The declaration gives
    // the name no meaning there, so the name is undefined in the bases clause of a
    // struct in a module, and denotes the outer struct in that of a nested struct.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I<T> {} struct S : I<This> {}",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I<T> {} func g<X : I<Outer>>(x: X) {} "
        "struct Outer { struct S : I<This> {} func f(s: S) { g(s); } }",
        "");

    // A property and a subscript have a member scope, which holds their accessors,
    // and give the name no meaning: inside an accessor, the name denotes the type
    // of the struct around the property.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { property p: Int { set(v: This); } }",
        "");
}

// The test `enumsAreNominalTypes` checks that what holds for the bases, the
// conformances and the members of a struct holds for an enum as well:
//
// - The conformance that a base of an enum states, and what the enum provides for
//   the requirements of its interface
// - The witness that an enum conforms to an interface, for a constraint
// - The functions and the constructors of an enum
// - The reports about a base of an enum that names no interface
//
SLANG_UNIT_TEST(enumsAreNominalTypes, NoRenderApi)
{
    // A base of an enum that names an interface states a conformance, and the
    // proposition holds the type of the enum.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I {} enum E : I { x } enum G<T> : I { y }",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})]) "
        "(Enum name:E members:[(Conformance ConformanceTarget:{E : I}) "
        "(EnumCase name:x Signature:{E})]) "
        "(Generic name:G parameters:[(GenericTypeParam name:T)] "
        "inner:(Enum members:[(Conformance ConformanceTarget:{G<T> : I}) "
        "(EnumCase name:y Signature:{G<T>})]))");

    // The members of the enum satisfy the requirements of the interface: a function
    // that is called on an instance, a function that is called on none, and a type
    // alias for an associated type.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I { func m() -> Int; } enum E : I { case a; func m() -> Int { return 1; } }",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})] "
        "members:[(Func name:m Signature:{(This) -> Int})]) "
        "(Enum name:E members:[(Conformance ConformanceTarget:{E : I} Satisfaction:{E.m}) "
        "(EnumCase name:a Signature:{E}) "
        "(Func name:m Signature:{(E) -> Int} Body:{(BlockStmt (Return 1))})])");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; func m() -> A; static func make() -> This; } "
        "enum E : I { case a; typealias A = Int; func m() -> Int { return 1; } "
        "static func make() -> E { return E.a; } }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } enum E : I { case a; }",
        "38100");

    // An enum is a generic argument for a type parameter whose constraint it meets,
    // by a conformance that it states or by an implied conformance, and a call
    // through the constraint reaches the function of the enum.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} enum E : I { x } func g<T: I>(a: T) {} func f(e: E) { g<E>(e); g(e); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface J : I {} enum E<T> : J { case a; } "
        "func g<T: I>(a: T) {} func f(e: E<Int>) { g(e); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m() -> Int; } enum E : I { case a; func m() -> Int { return 1; } } "
        "func g<T: I>(a: T) -> Int { return a.m(); } func f() -> Int { return g(E.a); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface I { associatedtype A : J; } enum E : J { x } "
        "struct S : I { typealias A = E; }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} enum E { x } func g<T: I>(a: T) {} func f(e: E) { g(e); }",
        "38021");

    // A function of an enum that is not `static` works on an instance of the enum,
    // and a constructor of an enum creates one.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "enum E { case a; func same() -> E { return this; } }",
        "(Enum name:E members:[(EnumCase name:a Signature:{E}) "
        "(Func name:same Signature:{(E) -> E} "
        "Body:{(BlockStmt (Return (Read (ThisExpr))))})])");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "enum E { case a; case b; init() { this = E.b; } func same() -> E { return this; } } "
        "func f() -> E { return E().same(); }",
        "");

    // A base of an enum that names a type other than an interface names the tag
    // type of the enum, which the checker does not read yet. The checker reports a
    // tag type after the first base, a tag type that is neither an integer type nor
    // `Bool`, and a base that names no type, such as a constant. A name of functions
    // that is no callee is no checked term, and the checker reports it as no type.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "enum E : Int { a }", "31431");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "enum E : Bool { a }", "31431");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "enum E : UInt { a }", "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} enum E : Int, I { a } func g<T: I>(a: T) {} func f(e: E) { g(e); }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} enum E : I, Int { a }",
        "30821");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S {} enum E : S { a }", "32000");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "enum E : Float { a }", "32000");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "enum E : (Int, Int) { a }", "32000");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "enum E : 3 { a }", "30812");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f() {} enum E : f { a }", "30060");
}

// The test `extensionsStateConformances` checks the conformances that the bases of an
// extension state for a nominal type:
//
// - The extended type of an extension, and the reports about an extension that the
//   checker does not support
// - The conformance that a base of an extension states, and the members that satisfy
//   the requirements of its interface
// - The witness that a nominal type conforms to an interface by an extension, for a
//   constraint
// - The generic extensions that apply to a type, and their constraints
// - The name `This` and the instance inside an extension
// - The members of an extension, which a term does not find in the type
//
SLANG_UNIT_TEST(extensionsStateConformances, NoRenderApi)
{
    // The fact of `ExtendedType` about an extension is the nominal type that the term
    // before the bases clause of the extension names, a struct or an enum, and the
    // proposition of a conformance of the extension is about that type. A function of
    // the extension that is called on an instance takes an instance of the type.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I { func m() -> Int; } struct S {} enum E { a } "
        "extension S : I { func m() -> Int { return 1; } } "
        "extension E : I { func m() -> Int { return 2; } }",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})] "
        "members:[(Func name:m Signature:{(This) -> Int})]) "
        "(Struct name:S) (Enum name:E members:[(EnumCase name:a Signature:{E})]) "
        "(Extension ExtendedType:{S} members:[(Conformance ConformanceTarget:{S : I} "
        "Satisfaction:{<Extension>.m}) "
        "(Func name:m Signature:{(S) -> Int} Body:{(BlockStmt (Return 1))})]) "
        "(Extension ExtendedType:{E} members:[(Conformance ConformanceTarget:{E : I} "
        "Satisfaction:{<Extension>.m}) "
        "(Func name:m Signature:{(E) -> Int} Body:{(BlockStmt (Return 2))})])");

    // The extended type can also be named through a type alias, and a generic extension
    // extends its extended type at each choice of generic arguments.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I {} struct Box<T> {} typealias IntBox = Box<Int>; "
        "extension IntBox : I {} extension<T> Box<T> : I {}",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})]) "
        "(Generic name:Box parameters:[(GenericTypeParam name:T)] inner:(Struct)) "
        "(TypeAlias name:IntBox Signature:{Box<Int>}) "
        "(Extension ExtendedType:{Box<Int>} members:[(Conformance "
        "ConformanceTarget:{Box<Int> : I})]) "
        "(Generic parameters:[(GenericTypeParam name:T)] inner:(Extension "
        "ExtendedType:{Box<T>} members:[(Conformance ConformanceTarget:{Box<T> : I})]))");

    // A requirement with a name is satisfied by a member of the extension, or by a
    // member of the nominal type, and the member of the extension stands first.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I { associatedtype A; func m() -> A; func n() -> Int; } "
        "struct S { func m() -> Int { return 1; } func n() -> Int { return 2; } } "
        "extension S : I { typealias A = Int; func n() -> Int { return 3; } }",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})] members:[(AssociatedType name:A) "
        "(Func name:m Signature:{(This) -> A}) (Func name:n Signature:{(This) -> Int})]) "
        "(Struct name:S members:[(Func name:m Signature:{(S) -> Int} "
        "Body:{(BlockStmt (Return 1))}) (Func name:n Signature:{(S) -> Int} "
        "Body:{(BlockStmt (Return 2))})]) "
        "(Extension ExtendedType:{S} members:[(Conformance ConformanceTarget:{S : I} "
        "Satisfaction:{Int} Satisfaction:{S.m} Satisfaction:{<Extension>.n}) "
        "(TypeAlias name:A Signature:{Int}) (Func name:n Signature:{(S) -> Int} "
        "Body:{(BlockStmt (Return 3))})])");

    // The type of a member of a generic nominal type is stated in terms of the generic
    // parameters of its declaration, and a conformance that an extension states takes
    // the member at the generic arguments of the extended type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m() -> T; associatedtype T; } struct Box<T> { var x : T; "
        "func m() -> T { return x; } } extension<U> Box<U> : I { typealias T = U; }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } struct S {} extension S : I {}",
        "38100");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } struct S { func m() -> Int { return 1; } } "
        "extension S : I {}",
        "38105");

    // A nominal type is a generic argument for a type parameter whose constraint it
    // meets by a conformance that an extension states, or by a conformance that such a
    // conformance implies, and a call through the constraint reaches the member that
    // satisfies the requirement.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m() -> Int; } struct S {} enum E { a } "
        "extension S : I { func m() -> Int { return 1; } } "
        "extension E : I { func m() -> Int { return 2; } } "
        "func g<T: I>(a: T) -> Int { return a.m(); } "
        "func f(s: S, e: E) -> Int { return g<S>(s) + g(s) + g(e); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface J : I {} struct S {} extension S : J {} "
        "func g<T: I>(a: T) {} func f(s: S) { g(s); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface I { associatedtype A : J; } struct X {} extension X : J {} "
        "struct S : I { typealias A = X; }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct V<T: I> {} interface I {} struct S {} extension S : I {} "
        "func f(v: V<S>) {}",
        "");

    // An extension of one type says nothing about another type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct R {} struct X {} extension X : I {} func g<T: I>(a: T) {} "
        "func f(r: R) { g<R>(r); }",
        "38021");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct Box<T> {} extension Box<Int> : I {} func g<T: I>(a: T) {} "
        "func f(a: Box<Int>, b: Box<Bool>) { g(a); g<Box<Bool>>(b); }",
        "38021");

    // A generic extension applies to a type that its extended type is at some generic
    // arguments, when each of its constraints holds for them.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S : I {} struct Box<T> {} extension<T: I> Box<T> : I {} "
        "struct V<T: I> {} func f(a: V<Box<Box<S>>>) {}",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S : I {} struct R {} struct Box<T> {} "
        "extension<T: I> Box<T> : I {} func g<T: I>(a: T) {} "
        "func f(a: Box<Box<S>>, b: Box<R>) { g(a); g<Box<R>>(b); }",
        "38021");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface J {} struct S : I {} struct Pair<A, B> {} "
        "extension<A, B> Pair<A, B> : J where A : I {} func g<T: J>(a: T) {} "
        "func f(a: Pair<S, Int>, b: Pair<Int, S>) { g(a); g<Pair<Int, S>>(b); }",
        "38021");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct Pair<A, B> {} extension<T> Pair<T, T> : I {} "
        "func g<T: I>(a: T) {} "
        "func f(a: Pair<Int, Int>, b: Pair<Int, Bool>) { g(a); g<Pair<Int, Bool>>(b); }",
        "38021");

    // Inside a generic extension, the extended type conforms by the extension itself,
    // at the generic parameters of the extension.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m() -> Int; } func g<T: I>(a: T) -> Int { return a.m(); } "
        "struct Box<T> {} extension<T: I> Box<T> : I { "
        "func m() -> Int { return 1; } func n(a: This) -> Int { return g(a) + g(this); } }",
        "");

    // A reference to a generic declaration at its own declared parameters is the self
    // reference of the declaration, even when the first witness that the checker finds
    // for one of its constraints is not the witness parameter of that constraint: when
    // a struct or an extension states a constraint twice, or when one constraint of an
    // extension follows from another constraint of it.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} "
        "struct Box<T : I> where T : I { func f(b : Box<T>) -> This { return b; } }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; func m() -> A; } interface J : I {} "
        "struct Box<T> {} extension<T : I> Box<T> : J where T : I "
        "{ typealias A = Int; func m() -> Int { return 1; } } "
        "struct S : I { typealias A = Int; func m() -> Int { return 1; } } "
        "func g<T : J>(a : T) -> T.A { return a.m(); } "
        "func f(s : Box<S>) -> Int { return g(s); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface J : I {} interface K0 {} interface K : K0 {} "
        "struct Box<T> {} extension<T : J> Box<T> : K where T : I {} "
        "struct S : J {} struct V<U : K0> {} func g<T : K>(v: V<T>) {} "
        "func f(v: V<Box<S>>) { g<Box<S>>(v); }",
        "");

    // An extension does not apply to a type when the extension application needs its
    // own answer, and the checker reports a chain of extension applications that is
    // longer than it follows.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface H { associatedtype A; } struct Box<T> {} "
        "extension<T : H> Box<T> : I where T.A : I {} "
        "struct S : H { typealias A = Box<S>; } func g<T: I>(a: T) {} "
        "func f(a: Box<S>) { g<Box<S>>(a); }",
        "38021");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface H { associatedtype A; } struct Box<T> {} "
        "extension<T : H> Box<T> : I where T.A : I {} "
        "struct G<X> : H { typealias A = Box<G<G<X>>>; } func g<T: I>(a: T) {} "
        "func f(a: Box<G<Int>>) { g<Box<G<Int>>>(a); g(a); }",
        "31441");

    // A cycle of extension applications that is no longer than the chain that the
    // checker follows ends where it comes back to its first application. Each
    // application of the cycle asks for the next one more than once, and the checker
    // keeps the answer that it found the first time. Without the kept answers, the
    // number of applications doubles with each struct of the cycle, so the cycle of
    // this check is long enough that the check does not end in a useful time then.
    //
    {
        const Index countOfStructs = 24;
        StringBuilder text;
        text << "interface I {} interface H { associatedtype A; } struct Box<T> {} "
             << "extension<T : H> Box<T> : I where T.A : I {} ";
        for (Index i = 0; i < countOfStructs; i++)
        {
            const Index indexOfNext = (i + 1) % countOfStructs;
            text << "struct S" << i << " : H { typealias A = Box<S" << indexOfNext << ">; } ";
        }
        text << "func g<T: I>(a: T) {} func f(a: Box<S0>) { g<Box<S0>>(a); }";
        SLANG_CHECK(getDiagnosticIDsOfModule(text.getUnownedSlice()) == "38021");
    }

    // One report covers a chain that is too long for the code of every scope: a
    // statement that declares a variable begins a scope, and so does another function.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface H { associatedtype A; } struct Box<T> {} "
        "extension<T : H> Box<T> : I where T.A : I {} "
        "struct G<X> : H { typealias A = Box<G<G<X>>>; } func g<T: I>(a: T) {} "
        "func f(a: Box<G<Int>>) { g(a); let y = 1; g(a); } func h(a: Box<G<Int>>) { g(a); }",
        "31441");

    // The report stands when the chain is first met where a call judges its candidates:
    // a judgment that an error blocks keeps its report, and a report that a call
    // discards with the universe of a candidate leaves no record, so a later request
    // reports the chain.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface H { associatedtype A; } struct Z : I {} struct Box<T> {} "
        "extension<T : H> Box<T> : I where T.A : I {} "
        "struct G<X> : H { typealias A = Box<G<G<X>>>; } "
        "extension Int : H { typealias A = Z; } "
        "extension Float : H { typealias A = Box<G<Int>>; } "
        "func g<T : H>(a: T) -> T where T.A : I { return a; } "
        "func h(a: Int) {} func h(a: Float) {} "
        "func f() { h(g(1)); let y = g(1.5); }",
        "31441");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface H { associatedtype A; } struct Z : I {} struct Box<T> {} "
        "extension<T : H> Box<T> : I where T.A : I {} "
        "struct G<X> : H { typealias A = Box<G<G<X>>>; } "
        "extension Int : H { typealias A = Z; } "
        "extension Float : H { typealias A = Box<G<Int>>; } "
        "func g<T : H>(a: T) -> T where T.A : I { return a; } "
        "func f() { let y: Float = g(1); }",
        "31441");

    // Several extensions can state one conformance, with constraints that lead from
    // each of several types to every other one. Where none of the extensions applies,
    // the checker finds the answer of each extension application once, and keeps it
    // when the application that it passed over ends without an extension that applies.
    // Where some of them apply, the answers that the checker found while it passed over
    // one of them no longer hold, and the checker reports that the first application
    // needs more applications than it follows. `typeThatConforms` is the index of the
    // struct whose first associated type conforms to the interface by itself, or -1
    // when no struct has such an associated type.
    //
    for (Index typeThatConforms : {Index(-1), Index(3)})
    {
        const Index countOfStructs = 8;
        StringBuilder text;
        text << "interface I {} struct Z : I {} struct Box<T> {} interface H { ";
        for (Index k = 0; k < countOfStructs; k++)
            text << "associatedtype A" << k << "; ";
        text << "} ";
        for (Index k = 0; k < countOfStructs; k++)
            text << "extension<T : H> Box<T> : I where T.A" << k << " : I {} ";
        for (Index i = 0; i < countOfStructs; i++)
        {
            text << "struct S" << i << " : H { ";
            for (Index k = 0; k < countOfStructs; k++)
            {
                text << "typealias A" << k << " = ";
                if (i == typeThatConforms && k == 0)
                    text << "Z; ";
                else
                    text << "Box<S" << k << ">; ";
            }
            text << "} ";
        }
        text << "func g<T: I>(a: T) {} func f(a: Box<S0>) { g<Box<S0>>(a); }";
        const char* expectedIDs = typeThatConforms == -1 ? "38021" : "31443";
        SLANG_CHECK(getDiagnosticIDsOfModule(text.getUnownedSlice()) == expectedIDs);
    }

    // A fact that the checker computes inside an extension application, and that needs
    // the answer of that application, depends on itself. The checker computes the facts
    // of a module in the order of its declarations, so the same declarations in another
    // order can have no such fact. The checker does not give a program one result in
    // both orders yet, as `checker.md` says, and these two checks record that limit.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface K {} interface L<T> {} struct V<X : J> {} "
        "struct Box<T> {} extension<T : K> Box<T> : J {} "
        "func f(x : V<Box<S>>) {} struct S : L<V<Box<S>>>, K {}",
        "31430");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface K {} interface L<T> {} struct V<X : J> {} "
        "struct Box<T> {} extension<T : K> Box<T> : J {} "
        "struct S : L<V<Box<S>>>, K {} func f(x : V<Box<S>>) {}",
        "");

    // Inside an extension, the name `This` denotes the extended type of the extension,
    // and `this` is an instance of it.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I {} struct S { var x : Int; } "
        "extension S : I { func m(a: This) -> This { return this; } "
        "func n() -> Int { return this.x; } }",
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})]) "
        "(Struct name:S members:[(Field name:x Signature:{Int})]) "
        "(Extension ExtendedType:{S} members:[(Conformance ConformanceTarget:{S : I}) "
        "(Func name:m Signature:{(S, S) -> S} "
        "Body:{(BlockStmt (Return (Read (ThisExpr))))} "
        "parameters:[(Param name:a Signature:{S})]) "
        "(Func name:n Signature:{(S) -> Int} "
        "Body:{(BlockStmt (Return (Read (Member (ThisExpr) x))))})])");

    // Inside an extension, a name alone denotes a member of the extended type, as it
    // does inside the declaration of the type: a field of the instance of the body, a
    // function that is called on that instance, a `static` function, and a type. A
    // generic extension reaches the member through its extended type, at the generic
    // parameters of the extension.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface I {} struct S { var x : Int; func g() -> Int { return 1; } } "
        "extension S : I { func n() -> Int { return x + g(); } }",
        "(Interface name:I parameters:[(ConformingTypeParam) (WitnessParam "
        "Signature:{This : I})]) (Struct name:S members:[(Field name:x "
        "Signature:{Int}) (Func name:g Signature:{(S) -> Int} Body:{(BlockStmt "
        "(Return 1))})]) (Extension ExtendedType:{S} members:[(Conformance "
        "ConformanceTarget:{S : I}) (Func name:n Signature:{(S) -> Int} "
        "Body:{(BlockStmt (Return (Call +<Int> (Read (Member (ThisExpr) x)) (Call S.g "
        "(Read (ThisExpr))))))})])");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S { var x : Int; static func h() -> Int { return 2; } "
        "typealias A = Int; } "
        "extension S : I { func n() -> A { return x + h(); } "
        "static func p() -> A { return h(); } }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct Box<T> { var content : T; func get() -> T { return content; } } "
        "extension<U> Box<U> : I { func n() -> U { return content; } "
        "func p() -> U { return get(); } }",
        "");

    // The lookup reaches the members of the extended type after the members of the
    // extension and before the declarations around the extension, and it shadows as it
    // does between any two scopes. A declaration inside the extension that is no
    // function is nearer to the term than a member of the extended type, and the name
    // denotes that declaration: a type alias of the extension, or a parameter of one of
    // its functions.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S { var x : Int; typealias A = Int; } "
        "extension S : I { typealias A = Float; "
        "func n() -> A { return 1.0; } func p(x : Bool) -> Bool { return x; } }",
        "");

    // A member of the extended type that is no function shadows a declaration around
    // the extension in the same way.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct A {} struct S { typealias A = Int; } "
        "extension S : I { func n() -> A { return 1; } }",
        "");

    // A function shadows nothing, so the functions with one name of the extension, of
    // the extended type and of the scopes around the extension are all candidates of a
    // call. The same holds for the functions of an operator.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} func h(a : Bool) -> Bool { return a; } "
        "struct S { func h(a : Int) -> Int { return a; } } "
        "extension S : I { func h(a : Float) -> Float { return a; } "
        "func n() -> Int { let b : Bool = h(true); let f : Float = h(1.0); return h(1); } }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} "
        "struct S { var v : Int; static func +(a : S, b : S) -> S { return a; } } "
        "extension S : I { func n(a : S) -> S { return a + a; } "
        "func p(a : Int) -> Int { return a + 1; } }",
        "");

    // A function of the extension and a member of the extended type that is no function
    // leave a name that both have ambiguous, as a function and another declaration of
    // two scopes around a term do.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S { var x : Int; } "
        "extension S : I { static func x() -> Float { return 1.0; } "
        "func n() -> Float { return x(); } }",
        "39999");

    // The search for a witness asks the declarations which `where` clauses matter to
    // it, and it looks a name up as the check of the clause does. Here the name `J` of
    // the clause means the type alias of the extended type, which is no interface, and
    // the checker reports that once.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface K { func m() -> Int; } interface J { func z() -> Int; } "
        "struct S { typealias J = Int; } "
        "extension S : K { func m() -> Int { return 1; } "
        "func g<T>(a : T) -> Int where T : J { return a.m(); } }",
        "31445");

    // A field is a part of an instance, so a name alone denotes a field of the extended
    // type only in a body that has an instance of that type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S { var x : Int; } "
        "extension S : I { static func n() -> Int { return x; } }",
        "31434");

    // When the checker has reported the extended type of an extension, it does not also
    // report a name inside the extension that no declaration has, which could be a
    // member of the type that the extension was meant to extend.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} extension Nope : I { func n(a : Zork) {} }",
        "30015");

    // The members of an extension are there to satisfy the requirements of its
    // conformances, and a term does not find them as members of the type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m() -> Int; } struct S {} "
        "extension S : I { func m() -> Int { return 1; } } "
        "func f(s: S) -> Int { return s.m(); }",
        "30027");

    // A base of an extension names an interface.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S {} struct X {} extension S : X {}",
        "31445");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "struct S {} extension S : Nope {}", "30015");

    // The checker reports an extended type that is no type. It does not support the
    // following extensions yet:
    //
    // - An extension of a type that is no nominal type
    // - A generic extension whose extended type does not determine each of its generic
    //   parameters
    // - A generic extension whose `where` clause states no conformance
    // - A generic extension that has a pack parameter
    // - An extension without generic parameters that has a `where` clause
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} extension Nope : I {}",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface J {} extension I : J {}",
        "30060");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I {} extension<T> T : I {}",
        "an extension of a type that is neither a struct nor an enum"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I {} extension (Int, Int) : I {}",
        "an extension of a type that is neither a struct nor an enum"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I {} struct S {} extension<T> S : I {}",
        "a generic parameter of an extension that the extended type does not determine"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I {} interface H { associatedtype A; } struct Box<T> {} "
        "extension<T : H> Box<T.A> : I {}",
        "a generic parameter of an extension that the extended type does not determine"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I {} struct Box<T> {} extension<T> Box<T> : I where T == Int {}",
        "an extension that states a `where` clause whose proposition is no conformance"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I {} struct Box<T> {} extension<each T> Box<Int> : I {}",
        "an extension with a pack parameter"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I {} interface J {} struct Box<T> {} "
        "extension Box<Int> : I where Int : J {}",
        "a `where` clause of an extension without generic parameters"));

    // When the checker has reported the extended type of an extension, it does not also
    // report that a constraint does not hold which that extension could have made hold,
    // so the module gets the one report on the extension. An extension of a generic
    // type parameter could apply to any type, so it keeps the checker from such a
    // report for every type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct Box<T> {} extension<T> Box<T> : I where T == Int {} "
        "func g<T: I>(a: T) {} func f(a: Box<Int>) { g(a); }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S {} extension<T> T : I {} "
        "func g<T: I>(a: T) {} func f(a: S) { g(a); }",
        "31431");
}

// The test `whereClausesStateConstraints` checks the witness parameter that stands
// for a `where` clause with a conformance proposition:
//
// - Its proposition, and the reports for a clause that the checker does not support
//   and for one that needs itself
// - The members that it gives the type parameter or the associated type that the
//   clause is about
// - The witness that a use of the declaration states for it, and the report for a
//   type that has none
// - The `where` clauses that the checker does not read
//
SLANG_UNIT_TEST(whereClausesStateConstraints, NoRenderApi)
{
    // The fact of `Signature` about the witness parameter of a `where` clause is the
    // proposition that the clause states: that the type which its subject names
    // conforms to the interface that it names. The subject is a type parameter, or
    // an associated type that a constraint of the declaration gives a type parameter.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface J {} interface I { associatedtype A; } "
        "func f<T : I, U>() where T.A : J where U : J {}",
        "(Interface name:J parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : J})]) "
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})] "
        "members:[(AssociatedType name:A)]) "
        "(Generic name:f parameters:[(GenericTypeParam name:T) (GenericTypeParam name:U) "
        "(WitnessParam Signature:{T : I}) (WitnessParam Signature:{T.A : J}) "
        "(WitnessParam Signature:{U : J})] inner:(Func Signature:{() -> ()} "
        "Body:{(BlockStmt)}))");

    // A `where` clause gives a type parameter the requirements of its interface, as
    // a constraint after the name of the type parameter does, and a type parameter
    // can have both.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I { func m() -> Int; static func s() -> Int; } "
        "func f<T>(a: T) -> Int where T : I { return a.m() + T.s(); }",
        "(BlockStmt (Return (Call +<Int> (Call T.m (Read a)) (Call T.s))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I { func m() -> Int; } interface J { func n() -> Int; } "
        "func f<T : I>(a: T) -> Int where T : J { return a.m() + a.n(); }",
        "(BlockStmt (Return (Call +<Int> (Call T.m (Read a)) (Call T.n (Read a)))))");

    // The subject of a clause can name an associated type that another clause gives
    // its type, in whichever order the clauses stand. The dump names a requirement
    // through the witness parameter of a clause by the subject of the clause.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I { func m() -> Int; } interface C { associatedtype E; func first() -> E; } "
        "func f<T>(a: T) -> Int where T.E.E : I where T.E : C where T : C "
        "{ return a.first().first().m(); }",
        "(BlockStmt (Return (Call T.E.E.m (Call T.E.first (Call T.first (Read a))))))");

    // A clause can be about a type parameter of a declaration around its own, and a
    // struct states `where` clauses for its members.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m() -> Int; } "
        "struct H<T> { var x: T; func f<U>(u: U) -> Int where T : I { return x.m(); } }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m() -> Int; } "
        "struct P<T> where T : I { var x: T; func f() -> Int { return x.m(); } }",
        "");

    // A use of the declaration states a witness for each clause, whether a term
    // states the generic arguments or the arguments of a call imply them, and the
    // code of the declaration passes the witness parameter of a clause on.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I { func m() -> Int; } struct S : I { func m() -> Int { return 1; } } "
        "func g<T>(a: T) -> Int where T : I { return a.m(); } "
        "func f(s: S) -> Int { return g<S>(s) + g(s); }",
        "(BlockStmt (Return (Call +<Int> (Call g<S> (Read s)) (Call g<S> (Read s)))))");
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface I {} interface C { associatedtype E; } struct S : I {} "
        "struct B : C { typealias E = S; } func g<T : C>(a: T) -> Int where T.E : I { return 1; } "
        "func f(b: B) -> Int { return g(b); }",
        "(BlockStmt (Return (Call g<B> (Read b))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} func g<T: I>(a: T) {} func f<T>(a: T) where T : I { g<T>(a); g(a); }",
        "");

    // A type that does not conform as a clause asks is reported for stated generic
    // arguments, with the declaration that states the clause, and makes a function
    // not applicable for inferred ones. The type need not be a generic argument.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} func g<T>(a: T) where T : I {} func f() { g<Int>(1); }",
        "31440");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} func g<T>(a: T) where T : I {} func f() { g(1); }",
        "31440");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I {} interface C { associatedtype E; } struct B : C { typealias E = Int; } "
        "func g<T : C>(a: T) where T.E : I {} func f(b: B) { g<B>(b); }",
        "type 'Int' does not conform to interface 'I', as a 'where' clause of function 'g' "
        "requires"));

    // A clause whose term has a diagnostic of its own gets no second one, and
    // neither does a use of a member of a type parameter that the clause could be
    // about. A member access on a struct is checked as in any other function.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "func f<T>() where T : Nope {}", "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct A {} func f<T>() where T : A {}",
        "31445");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} func f<T>() where T.A : I {}",
        "30027");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "func f<T>(a: T) where T : Nope { a.m(); }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var x: Int; } func f<T>(s: S) -> Int where T : Nope { return s.y; }",
        "30027 30015");

    // The checker supports a subject that is the name of a generic type parameter,
    // or a member access that names an associated type, where the name at the start
    // of the subject is that of a generic type parameter, or is `This` inside an
    // interface. It reports a clause about a struct, a subject with generic
    // arguments, and a subject that names its type through a type alias.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface I { associatedtype A; func m<U>(u: U) where This.A : J; }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct H<T> { typealias X = T; func f<U>() where X : I {} }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct S {} func f<T>() where S : I {}",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct H<T> { typealias X = T; } func f<U>() where H<U>.X : I {}",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface C { associatedtype E; } "
        "struct H<T : C> { typealias X = T.E; func f<U>() where X : I {} }",
        "31431");

    // The interface of a clause can name a member of the type that the clause is
    // about when another constraint gives the type that member. When only the clause
    // itself could, its proposition needs itself.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J<X> {} interface C { associatedtype E; } "
        "func f<T>() where T : C where T : J<T.E> {}",
        "");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface J<X> { associatedtype E; } func f<T>() where T : J<T.E> {}",
        "the constraint of a `where` clause of function 'f' depends on itself"));

    // The subject of one clause can need a second clause, while the interface of a
    // third clause about the same type needs the first. No clause then needs
    // itself, in whichever order the clauses stand, because the third clause names
    // an interface that does not require the member that the subject names.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface C { associatedtype A; } interface J { associatedtype B; } interface K<X> {} "
        "func f<T>() where T.A : J where T : K<T.A.B> where T : C {}",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface C { associatedtype A; } interface J { associatedtype B; } interface K<X> {} "
        "func f<T>() where T : K<T.A.B> where T.A : J where T : C {}",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface C { associatedtype A; } interface J { associatedtype B; } interface K<X> {} "
        "func f<T : C>() where T.A : J where T : K<T.A.B> {}",
        "");

    // A clause whose subject the checker does not read gets one report. A use that
    // the clause could make valid gets none: a member of a type that the clause
    // could be about, and a generic argument that it could give a witness.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } func f<T>(x: T) where (T) : I { x.m(); }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } struct S {} func g<U : I>(u: U) {} "
        "func f<T>(s: S) where S : I { s.m(); g(s); }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; func m() -> A; } interface J { func n(); } "
        "struct H<T : I> { typealias B = T.A; func g<U>(x: T) where B : J { x.m().n(); } }",
        "31431");

    // A clause can state what another constraint states already: what a type
    // parameter states after its name, what an outer declaration states, or what
    // the declaration of an associated type states. The type has one witness of the
    // proposition, so a name finds a requirement of the interface once.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } func f<T : I>(a: T) where T : I { a.m(); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } "
        "struct H<T : I> { var t: T; func f<U>(u: U) where T : I { t.m(); } }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J { func n(); } interface I { associatedtype A : J; func m() -> A; } "
        "func f<T : I>(a: T) where T.A : J { a.m().n(); }",
        "");

    // A `where` clause of a declaration without a generic parameters clause has no
    // witness parameter, so the checker does not read it, and reports a member that
    // a type parameter would have through it as no member of the type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { func m(); } struct H<T> { var x: T; func f() where T : I { x.m(); } }",
        "30027");
}

// The test `basesOfAssociatedTypesAreRequirements` checks the conformance requirement
// that each base of an associated type states:
//
// - Its proposition
// - The witness with which a struct satisfies it, and the report for a struct that
//   has none
// - The members and the witnesses that it gives the associated type of a type
//   parameter
// - The requirements that a term reaches through it
// - The reports of a requirement that needs itself through conformances
//
SLANG_UNIT_TEST(basesOfAssociatedTypesAreRequirements, NoRenderApi)
{
    // A base of an associated type states a conformance requirement, which is a
    // requirement of the interface that stands after the associated type. Its
    // proposition says that the associated type, which the interface names through
    // its self witness, conforms to the interface of the base.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface J {} interface K<E> {} "
        "interface I { associatedtype B; associatedtype A : J, K<B>; }",
        "(Interface name:J parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : J})]) "
        "(Generic name:K parameters:[(GenericTypeParam name:E)] "
        "inner:(Interface parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : K<E>})])) "
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})] members:["
        "(AssociatedType name:B) (AssociatedType name:A) "
        "(ConformanceRequirement Signature:{A : J}) "
        "(ConformanceRequirement Signature:{A : K<B>})])");

    // A base that names no interface is reported as a constraint that names none is,
    // and a base with a diagnostic of its own gets no second one. An associated type
    // outside an interface has no conformance requirement, so its base is not read.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A : Int; }",
        "31445");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A : Nope; } struct S : I { typealias A = Int; }",
        "30015");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { associatedtype A : Nope; }",
        "31400");

    // A base with a diagnostic of its own does not keep the checker from judging a
    // later base of the associated type.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface K {} interface I { associatedtype A : Nope, K; } "
        "struct S : I { typealias A = Int; }",
        "30015 38105");
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface K {} interface I { associatedtype A : Nope, K; } "
        "struct X : K {} struct S : I { typealias A = X; }",
        "(Conformance ConformanceTarget:{S : I} Satisfaction:{X} Satisfaction:{<error>} "
        "Satisfaction:{X.<Conformance>})");

    // A struct satisfies a conformance requirement with a witness that the type with
    // which it satisfies the associated type conforms to the interface of the base:
    // a conformance of a struct, or a witness parameter of the struct. The dump
    // writes a conformance and a witness parameter, which have no name, as their
    // content class.
    //
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface J {} interface I { associatedtype A : J; } "
        "struct X : J {} struct S : I { typealias A = X; }",
        "(Conformance ConformanceTarget:{S : I} Satisfaction:{X} "
        "Satisfaction:{X.<Conformance>})");
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface J {} interface I { associatedtype A : J; } "
        "struct S<U : J> : I { typealias A = U; }",
        "(Conformance ConformanceTarget:{S<U> : I} Satisfaction:{U} "
        "Satisfaction:{<WitnessParam>})");

    // The base can name another associated type of the interface, and the struct
    // must then conform at the type with which it satisfies that associated type. A
    // struct that lacks that other associated type gets the report of that alone.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J<E> {} interface I { associatedtype B; associatedtype A : J<B>; } "
        "struct X : J<Int> {} struct S : I { typealias B = Int; typealias A = X; }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J<E> {} interface I { associatedtype B; associatedtype A : J<B>; } "
        "struct X : J<Int> {} struct S : I { typealias B = Float; typealias A = X; }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J<E> {} interface I { associatedtype B; associatedtype A : J<B>; } "
        "struct X : J<Int> {} struct S : I { typealias A = X; }",
        "38100");

    // A type that does not conform is reported at the member that satisfies the
    // associated type, once for all the bases of the associated type. A struct that
    // lacks the associated type gets the report of that alone.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface I { associatedtype A : J; } struct S : I { struct A {} }",
        "38105");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface J {} interface I { associatedtype A : J; }\n"
        "struct S : I {\n"
        "typealias A = Int; }",
        "| typealias A = Int; }"));
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface K {} interface I { associatedtype A : J, K; } "
        "struct X : J {} struct S : I { typealias A = X; }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface K {} interface I { associatedtype A : J, K; } "
        "struct X {} struct S : I { typealias A = X; }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface I { associatedtype A : J; } struct S : I {}",
        "38100");

    // The checker does not read every statement that a type conforms to an
    // interface. Where it finds no witness for a conformance requirement and such a
    // statement could give one, it reports the conformance as not supported.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface I { associatedtype A : J; } "
        "struct H<T> { struct S : I where T : J { typealias A = T; } }",
        "31431");

    // A base can need a witness that another base of the same associated type
    // states, for a generic argument or for a member of the associated type. A base
    // that needs a witness of its own proposition depends on itself.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface K {} interface J<E> {} struct V<T : K> {} "
        "interface I { associatedtype A : J<V<A>>, K; }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface K { associatedtype B; } interface J<E> {} "
        "interface I { associatedtype A : J<A.B>, K; }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface K {} interface J<E> {} struct V<T : K> {} "
        "interface I { associatedtype A : J<V<A>>; }",
        "31430");

    // An associated type may conform to the interface that declares it, and a struct
    // may satisfy such an associated type with itself.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A : I; func m() -> A; } "
        "struct S : I { typealias A = S; func m() -> S { return this; } } "
        "func g<T : I>(t: T) -> T.A.A { return t.m().m(); } "
        "func f(s: S) -> S { return g(s); }",
        "");

    // The associated type of a type parameter has the members of the interfaces of
    // its bases, which a term reaches through the reference to a conformance
    // requirement through the witness parameter. The dump writes such a member after
    // the associated type.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface J { func n() -> Int; static func q() -> Int; } "
        "interface I { associatedtype A : J; func m() -> A; } "
        "func f<T : I>(t: T) -> Int { return t.m().n() + T.A.q(); }",
        "(BlockStmt (Return (Call +<Int> (Call T.A.n (Call T.m (Read t))) (Call "
        "T.A.q))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J { func n() -> Int; } interface I { associatedtype A : J; func m() -> A; } "
        "func f<T : I>(t: T) { t.m().nope(); }",
        "30027");

    // A member access on an associated type whose base has a diagnostic gets no
    // second one.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J { func n() -> Int; } interface I { associatedtype A : Nope; func m() -> A; } "
        "func f<T : I>(t: T) -> Int { let z = t.m().n(); return t.m().q(); }",
        "30015");

    // A name that the interface of only one base requires is a member of the
    // associated type. The checker does not gather the members that the interfaces
    // of two bases require under one name yet, and reports such a name as not
    // supported, in an expression and in a type term.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J { func n() -> Int; } interface K { func k() -> Int; } "
        "interface I { associatedtype A : J, K; func m() -> A; } "
        "func f<T : I>(t: T) -> Int { return t.m().n() + t.m().k(); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J { func n() -> Int; } interface K { func n() -> Int; } "
        "interface I { associatedtype A : J, K; func m() -> A; } "
        "func f<T : I>(t: T) -> Int { return t.m().n(); }",
        "31431");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J { associatedtype B; } interface K { associatedtype B; } "
        "interface I { associatedtype A : J, K; } func f<T : I>(t: T.A.B) {}",
        "31431");

    // An associated type of the interface of a base is a member as well, inside the
    // interface and through a type parameter, and so on along a chain of bases. At a
    // conformance of a struct, `T.A.B` is the type with which the struct that
    // satisfies `A` satisfies `B`.
    //
    SLANG_CHECK_RENDERING(
        renderFacts,
        "interface J { associatedtype B; } "
        "interface I { associatedtype A : J; func m() -> A.B; } "
        "func f<T : I>(t: T) -> T.A.B { return t.m(); }",
        "(Interface name:J parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : J})] members:["
        "(AssociatedType name:B)]) "
        "(Interface name:I parameters:[(ConformingTypeParam) "
        "(WitnessParam Signature:{This : I})] members:["
        "(AssociatedType name:A) (ConformanceRequirement Signature:{A : J}) "
        "(Func name:m Signature:{(This) -> A.B})]) "
        "(Generic name:f parameters:[(GenericTypeParam name:T) (WitnessParam Signature:{T : I})] "
        "inner:(Func Signature:{(T) -> T.A.B} Body:{(BlockStmt (Return (Call T.m (Read t))))} "
        "parameters:[(Param name:t Signature:{T})]))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J { associatedtype B; } "
        "interface I { associatedtype A : J; func m() -> A.B; } "
        "struct X : J { typealias B = Int; } "
        "struct S : I { typealias A = X; func m() -> Int { return 1; } } "
        "func g<T : I>(t: T) -> T.A.B { return t.m(); } "
        "func f(s: S) -> Int { return g(s); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J { associatedtype B; } "
        "interface I { associatedtype A : J; func m() -> A.B; } "
        "struct X : J { typealias B = Int; } "
        "struct S : I { typealias A = X; func m() -> Float { return 1.5; } }",
        "38105");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface K {} interface J { associatedtype C : K; } "
        "interface I { associatedtype A : J; } "
        "struct Z : K {} struct X : J { typealias C = Z; } struct S : I { typealias A = X; } "
        "func h<T : I>(t: T, c: T.A.C) {} func f(s: S, z: Z) { h(s, z); }",
        "");

    // The reference to a conformance requirement through a witness is a witness that
    // the associated type conforms to the interface of the base. A generic
    // declaration with a constraint takes it for the associated type as a type
    // argument, stated or inferred. The associated type has no witness for an
    // interface that none of its bases names, and a base with a diagnostic of its own
    // keeps the checker from telling whether the associated type conforms.
    //
    SLANG_CHECK_RENDERING(
        renderBodyOfF,
        "interface J {} interface I { associatedtype A : J; func m() -> A; } "
        "func k<U : J>(u: U) -> Int { return 1; } "
        "func f<T : I>(t: T) -> Int { return k(t.m()) + k<T.A>(t.m()); }",
        "(BlockStmt (Return (Call +<Int> (Call k<T.A> (Call T.m (Read t))) (Call "
        "k<T.A> (Call T.m (Read t))))))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface I { associatedtype A : J; } "
        "struct V<W : J> {} func f<T : I>(v: V<T.A>) {}",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface K {} interface I { associatedtype A : J; func m() -> A; } "
        "func k<U : K>(u: U) {} func f<T : I>(t: T) { k(t.m()); }",
        "38021");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface I { associatedtype A : Nope, J; func m() -> A; } "
        "func k<U : J>(u: U) {} func f<T : I>(t: T) { k(t.m()); }",
        "30015");

    // We do not read a `where` clause of an associated type yet, so we judge neither
    // such an associated type nor its conformance requirements, and report a
    // conformance to the interface as not supported.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J {} interface K {} interface I { associatedtype A : J where A : K; } "
        "struct X : J {} struct S : I { typealias A = X; }",
        "31431");
    SLANG_CHECK_RENDERING(
        renderConformancesOfS,
        "interface J {} interface K {} interface I { associatedtype A : J where A : K; } "
        "struct X : J {} struct S : I { typealias A = X; }",
        "(Conformance ConformanceTarget:{S : I} Satisfaction:{<error>} Satisfaction:{<error>})");

    // What a struct states for a requirement can name a requirement through a
    // conformance, so one such requirement can need another. The checker reports a
    // requirement that needs itself in that way as a fact that depends on itself, and
    // a chain of such requirements that goes on without a repeat as too long. It
    // reports each once, however many terms need it.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A : I; } struct P<T : I> : I { typealias A = T.A.A; } "
        "struct S : I { typealias A = P<S>; } func f(x: P<S>.A, y: P<S>.A) {}",
        "31430");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A : I; } struct P<T : I> : I { typealias A = T.A.A; } "
        "struct S<X> : I { typealias A = P<S<S<X>>>; } "
        "func f(x: P<S<Int>>.A, y: P<S<Int>>.A) {}",
        "31439");
}

//
// # Initial Values
//

// The test `initializerGivesVariablesTheirTypes` checks the initial value of a variable
// outside a function, and the type that a variable takes from it.
//
SLANG_UNIT_TEST(initializerGivesVariablesTheirTypes, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderFacts,
        "@Global var g = 3 * 4; @Global let h: Float = 10;",
        "(GlobalVar name:g Signature:{Int} Initializer:{(Call *<Int> 3 4)}) "
        "(GlobalVar name:h Signature:{Float32} Initializer:{10})");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "@Global var g = h; @Global var h = 1.5;",
        "(GlobalVar name:g Signature:{Float32} Initializer:{(Read h)}) "
        "(GlobalVar name:h Signature:{Float32} Initializer:{1.5})");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g: Bool = 1;", "30019");

    // A variable whose type comes from a value that uses the variable depends on
    // itself.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Global var g = g;", "31430");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "@Global var g = h; @Global var h = g;",
        "31430");
}

//
// # The Core Module
//

// The test `moduleSeesDeclarationsOfCoreModule` checks that a module can name a type of
// the core module without an import, that a struct of the module hides a type of the
// core module with the same name, and that an `import` declaration is reported as not
// supported yet.
//
SLANG_UNIT_TEST(moduleSeesDeclarationsOfCoreModule, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderFacts,
        "func f(a: Int, b: Float) -> Bool {}",
        "(Func name:f Signature:{(Int, Float32) -> Bool} Body:{(BlockStmt)} "
        "parameters:[(Param name:a Signature:{Int}) (Param name:b Signature:{Float32})])");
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
// one diagnostic for each cycle, and that the facts of a cycle are complete.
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

    // Two cycles can also end at one fact: here `A` depends on itself through `B` and
    // through `C`.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "typealias A = (B, C); typealias B = A; typealias C = A;",
        "31430 31430");

    // The value of a compile-time constant is its initial value, so two constants
    // that state their types and are defined through each other are a cycle as well.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "@Compile let a: Int = b; @Compile let b: Int = a;",
        "31430");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfModule, "@Compile let a: Int = a;", "31430");
    SLANG_CHECK_RENDERING(
        renderFacts,
        "typealias A = B; typealias B = (A, ());",
        "(TypeAlias name:A Signature:{<error>}) (TypeAlias name:B Signature:{<error>})");

    // The diagnostic names the fact, and a note names each step of the cycle.
    //
    SLANG_CHECK(doesDiagnosticOutputHold(
        "typealias A = B; typealias B = A;",
        "the type that type alias 'A' names depends on itself"));
    SLANG_CHECK(doesDiagnosticOutputHold(
        "typealias A = B; typealias B = A;",
        "the type that type alias 'B' names depends on the type that type alias 'A' names"));

    // A base of a struct can need a witness that another base of the struct gives,
    // in either order of the two bases, and that is no cycle. A base that needs a
    // witness that only the base itself could give is one, and so is a constraint
    // that needs its own witness.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct V<T: I> {} interface J<E> {} struct S : J<V<S>>, I {}",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct V<T: I> {} interface J<E> {} struct S : I, J<V<S>> {}",
        "");

    // A base can also need a witness that only bases imply. That is no cycle when
    // the base that implies the witness stands before the base that needs it. When
    // it stands after, the base that needs the witness could imply an earlier one
    // itself, so which witness is the first depends on the proposition of that very
    // base, and the checker reports the cycle.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface K : I {} interface J<E> : I {} struct V<T: I> {} "
        "struct S : K, J<V<S>> {}",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface K : I {} interface J<E> : I {} struct V<T: I> {} "
        "struct S<T> : K, J<V<S<T>>> {} func g<X : I>(x: X) {} "
        "func f(s: S<Int>, v: V<S<Int>>) { g(s); }",
        "");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} interface K : I {} interface J<E> : I {} struct V<T: I> {} "
        "struct S : J<V<S>>, K {}",
        "31430");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I {} struct V<T: I> {} interface J<E> {} struct S : J<V<S>> {}",
        "31430");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I {} struct V<T: I> {} interface J<E> {} struct S : J<V<S>> {}",
        "what a base of struct 'S' states depends on itself"));
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J<E> {} struct V<T: J<V<T>>> {}",
        "31430");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface J<E> {} struct V<T: J<V<T>>> {}",
        "the constraint of generic type parameter 'T' depends on itself"));

    // The type alias that satisfies an associated type can name a type that is that
    // associated type through the conformance itself, which is a cycle.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A; } struct V<T: I> { typealias B = T.A; } "
        "struct S : I { typealias A = V<S>.B; }",
        "31430");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I { associatedtype A; } struct V<T: I> { typealias B = T.A; } "
        "struct S : I { typealias A = V<S>.B; }",
        "the type that type alias 'A' names depends on what satisfies associated type 'A' for "
        "a conformance of struct 'S'"));

    // The type alias can also name a type that the struct reaches through a base of
    // the associated type, and the cycle then holds the fact about the conformance
    // requirement of that base.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface J { associatedtype B; } interface I { associatedtype A : J; } "
        "struct V<T: I> { typealias C = T.A.B; } struct S : I { typealias A = V<S>.C; }",
        "31430");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface J { associatedtype B; } interface I { associatedtype A : J; } "
        "struct V<T: I> { typealias C = T.A.B; } struct S : I { typealias A = V<S>.C; }",
        "the type that type alias 'A' names depends on what satisfies a base of associated "
        "type 'A' for a conformance of struct 'S'"));

    // A base of an associated type that names a member of that associated type
    // needs the bases of the associated type in order to find the member, which is a
    // cycle.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "interface I { associatedtype A : A.B; }",
        "31430");
    SLANG_CHECK(doesDiagnosticOutputHold(
        "interface I { associatedtype A : A.B; }",
        "what a base of associated type 'A' states depends on itself"));

    // A use of a declaration that needs no fact about the declaration is no cycle.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfModule,
        "struct S { var s: S; func f(s: S) -> S {} } typealias T = S;",
        "");
}

//
// # The Verifier of Body Nodes
//

// The test `bodyVerifierRejectsMalformedNodes` checks that `verifyBodyNode` rejects a
// node that lacks what `hir.md` gives a node of its class. The checker creates no such
// node, so the test builds each node by hand.
//
SLANG_UNIT_TEST(bodyVerifierRejectsMalformedNodes, NoRenderApi)
{
    MemoryArena arena(16 * 1024);
    ValueTable values(arena);
    StringBuilder problem;

    // An `ErrorExpr` has the error value as its type.
    //
    BodyNode errorExpr;
    errorExpr.nodeClass = BodyNodeClass::ErrorExpr;
    errorExpr.classifier = values.getErrorValue();
    SLANG_CHECK(verifyBodyNode(&errorExpr, problem));
    errorExpr.classifier = values.getUnitType();
    SLANG_CHECK(!verifyBodyNode(&errorExpr, problem));
    errorExpr.classifier = values.getErrorValue();

    // A `ThisExpr` is a place.
    //
    const Value* const typeOfThis =
        values.getTupleType(makeConstArrayView(&errorExpr.classifier, 0));
    BodyNode thisExpr;
    thisExpr.nodeClass = BodyNodeClass::ThisExpr;
    thisExpr.classifier = typeOfThis;
    SLANG_CHECK(!verifyBodyNode(&thisExpr, problem));
    thisExpr.isPlace = true;

    // Every place allows reading, and only a place allows an access.
    //
    SLANG_CHECK(!verifyBodyNode(&thisExpr, problem));
    thisExpr.accesses = Access::Read;
    SLANG_CHECK(verifyBodyNode(&thisExpr, problem));
    errorExpr.accesses = Access::Read;
    SLANG_CHECK(!verifyBodyNode(&errorExpr, problem));
    errorExpr.accesses = 0;
    SLANG_CHECK(verifyBodyNode(&errorExpr, problem));

    // A `Read` has the type of the place that it reads.
    //
    const BodyNode* const placeOfRead = &thisExpr;
    BodyNode read;
    read.nodeClass = BodyNodeClass::Read;
    read.classifier = typeOfThis;
    read.children = makeConstArrayView(&placeOfRead, 1);
    SLANG_CHECK(verifyBodyNode(&read, problem));
    read.classifier = values.getErrorValue();
    SLANG_CHECK(!verifyBodyNode(&read, problem));
    read.classifier = typeOfThis;

    // A `MakeTuple` has the tuple type of the types of its elements.
    //
    const BodyNode* const elementOfTuple = &read;
    BodyNode tuple;
    tuple.nodeClass = BodyNodeClass::MakeTuple;
    tuple.classifier = values.getTupleType(makeConstArrayView(&typeOfThis, 1));
    tuple.children = makeConstArrayView(&elementOfTuple, 1);
    SLANG_CHECK(verifyBodyNode(&tuple, problem));
    tuple.classifier = typeOfThis;
    SLANG_CHECK(!verifyBodyNode(&tuple, problem));

    // A `DefaultValue` names a parameter.
    //
    BodyNode defaultValue;
    defaultValue.nodeClass = BodyNodeClass::DefaultValue;
    defaultValue.classifier = typeOfThis;
    SLANG_CHECK(!verifyBodyNode(&defaultValue, problem));

    // An `Element` has an array whose type is an array type, which no tuple type is.
    //
    const BodyNode* const partsOfElement[] = {&thisExpr, &read};
    BodyNode element;
    element.nodeClass = BodyNodeClass::Element;
    element.classifier = typeOfThis;
    element.children = makeConstArrayView(partsOfElement, 2);
    SLANG_CHECK(!verifyBodyNode(&element, problem));

    // A `MakeArray` has an array type, which no tuple type is.
    //
    BodyNode makeArray;
    makeArray.nodeClass = BodyNodeClass::MakeArray;
    makeArray.classifier = typeOfThis;
    SLANG_CHECK(!verifyBodyNode(&makeArray, problem));

    // A `MakeVector` and a `MakeVectorFromScalar` have a vector type, which no tuple
    // type is.
    //
    BodyNode makeVector;
    makeVector.nodeClass = BodyNodeClass::MakeVector;
    makeVector.classifier = typeOfThis;
    SLANG_CHECK(!verifyBodyNode(&makeVector, problem));
    makeVector.nodeClass = BodyNodeClass::MakeVectorFromScalar;
    makeVector.children = makeConstArrayView(&elementOfTuple, 1);
    SLANG_CHECK(!verifyBodyNode(&makeVector, problem));

    // A jump names a loop that is around it, whatever the class of the loop.
    //
    BodyNode loop;
    BodyNode otherLoop;
    BodyNode jump;
    const BodyNode* const partsOfLoop[] = {&errorExpr, &jump, &jump, &jump};
    loop.nodeClass = BodyNodeClass::While;
    loop.children = makeConstArrayView(partsOfLoop, 2);
    otherLoop.nodeClass = BodyNodeClass::While;
    jump.nodeClass = BodyNodeClass::Break;
    jump.target = &loop;
    SLANG_CHECK(verifyBodyNode(&loop, problem));
    loop.nodeClass = BodyNodeClass::DoWhile;
    SLANG_CHECK(verifyBodyNode(&loop, problem));
    loop.nodeClass = BodyNodeClass::For;
    SLANG_CHECK(verifyBodyNode(&loop, problem));
    jump.target = &otherLoop;
    SLANG_CHECK(!verifyBodyNode(&loop, problem));
    jump.target = &loop;

    // A `For` can have a step after the statement that it repeats, and nothing after
    // the step. No other loop has a step.
    //
    loop.children = makeConstArrayView(partsOfLoop, 3);
    SLANG_CHECK(verifyBodyNode(&loop, problem));
    loop.children = makeConstArrayView(partsOfLoop, 4);
    SLANG_CHECK(!verifyBodyNode(&loop, problem));
    loop.nodeClass = BodyNodeClass::DoWhile;
    loop.children = makeConstArrayView(partsOfLoop, 3);
    SLANG_CHECK(!verifyBodyNode(&loop, problem));

    // A `Switch` holds its subject and then its cases, at most one of which has no
    // value. A `Break` can leave a `Switch`, and a `Continue` cannot continue one.
    //
    BodyNode blockOfCase;
    BodyNode switchCase;
    BodyNode otherSwitchCase;
    BodyNode switchNode;
    const BodyNode* const statementsOfCase[] = {&jump};
    const BodyNode* const partsOfCase[] = {&blockOfCase};
    const BodyNode* const partsOfSwitch[] = {&read, &switchCase, &otherSwitchCase};
    blockOfCase.nodeClass = BodyNodeClass::BlockStmt;
    blockOfCase.children = makeConstArrayView(statementsOfCase, 1);
    switchCase.nodeClass = BodyNodeClass::SwitchCase;
    switchCase.children = makeConstArrayView(partsOfCase, 1);
    otherSwitchCase.nodeClass = BodyNodeClass::SwitchCase;
    otherSwitchCase.children = makeConstArrayView(partsOfCase, 1);
    switchNode.nodeClass = BodyNodeClass::Switch;
    switchNode.children = makeConstArrayView(partsOfSwitch, 2);
    jump.nodeClass = BodyNodeClass::Break;
    jump.target = &switchNode;
    SLANG_CHECK(verifyBodyNode(&switchNode, problem));
    jump.nodeClass = BodyNodeClass::Continue;
    SLANG_CHECK(!verifyBodyNode(&switchNode, problem));
    jump.nodeClass = BodyNodeClass::Break;
    switchNode.children = makeConstArrayView(partsOfSwitch, 3);
    SLANG_CHECK(!verifyBodyNode(&switchNode, problem));

    // The values of the cases are constants of the type of the subject, and no value
    // stands in two cases. The subject is a value, and no place.
    //
    const Value* const constantOne = values.getIntValue(typeOfThis, 1);
    const Value* const constantTwo = values.getIntValue(typeOfThis, 2);
    const Value* const typeOfTuple = values.getTupleType(makeConstArrayView(&typeOfThis, 1));
    BodyNode valueOfFirstCase;
    BodyNode valueOfSecondCase;
    BodyNode firstCase;
    BodyNode secondCase;
    const BodyNode* const partsOfFirstCase[] = {&valueOfFirstCase, &blockOfCase};
    const BodyNode* const partsOfSecondCase[] = {&valueOfSecondCase, &blockOfCase};
    const BodyNode* const partsOfCaseOfRead[] = {&read, &blockOfCase};
    const BodyNode* const partsOfSwitchOnValue[] = {&read, &firstCase, &secondCase};
    const BodyNode* const partsOfSwitchOnPlace[] = {&thisExpr, &firstCase, &secondCase};
    valueOfFirstCase.nodeClass = BodyNodeClass::ValueExpr;
    valueOfFirstCase.value = constantOne;
    valueOfFirstCase.classifier = typeOfThis;
    valueOfSecondCase.nodeClass = BodyNodeClass::ValueExpr;
    valueOfSecondCase.value = constantTwo;
    valueOfSecondCase.classifier = typeOfThis;
    firstCase.nodeClass = BodyNodeClass::SwitchCase;
    firstCase.children = makeConstArrayView(partsOfFirstCase, 2);
    secondCase.nodeClass = BodyNodeClass::SwitchCase;
    secondCase.children = makeConstArrayView(partsOfSecondCase, 2);
    switchNode.children = makeConstArrayView(partsOfSwitchOnValue, 3);
    SLANG_CHECK(verifyBodyNode(&switchNode, problem));
    valueOfSecondCase.value = constantOne;
    SLANG_CHECK(!verifyBodyNode(&switchNode, problem));
    valueOfSecondCase.value = values.getIntValue(typeOfTuple, 2);
    valueOfSecondCase.classifier = typeOfTuple;
    SLANG_CHECK(!verifyBodyNode(&switchNode, problem));
    valueOfSecondCase.value = constantTwo;
    valueOfSecondCase.classifier = typeOfThis;
    secondCase.children = makeConstArrayView(partsOfCaseOfRead, 2);
    SLANG_CHECK(!verifyBodyNode(&switchNode, problem));
    secondCase.children = makeConstArrayView(partsOfSecondCase, 2);
    switchNode.children = makeConstArrayView(partsOfSwitchOnPlace, 3);
    SLANG_CHECK(!verifyBodyNode(&switchNode, problem));

    // A `Defer` holds one statement. A jump beneath it leaves or continues a statement
    // beneath it, and no `Return` stands beneath it.
    //
    BodyNode defer;
    BodyNode loopAroundDefer;
    BodyNode returnNode;
    const BodyNode* const partsOfDefer[] = {&loop, &loop};
    const BodyNode* const partsOfLoopAroundDefer[] = {&errorExpr, &defer};
    const BodyNode* const returnOfDefer = &returnNode;
    loop.nodeClass = BodyNodeClass::While;
    loop.children = makeConstArrayView(partsOfLoop, 2);
    jump.target = &loop;
    defer.nodeClass = BodyNodeClass::Defer;
    defer.children = makeConstArrayView(partsOfDefer, 1);
    loopAroundDefer.nodeClass = BodyNodeClass::While;
    loopAroundDefer.children = makeConstArrayView(partsOfLoopAroundDefer, 2);
    returnNode.nodeClass = BodyNodeClass::Return;
    SLANG_CHECK(verifyBodyNode(&loopAroundDefer, problem));
    defer.children = makeConstArrayView(partsOfDefer, 2);
    SLANG_CHECK(!verifyBodyNode(&loopAroundDefer, problem));
    defer.children = makeConstArrayView(partsOfDefer, 1);
    jump.target = &loopAroundDefer;
    SLANG_CHECK(!verifyBodyNode(&loopAroundDefer, problem));
    jump.target = &loop;
    SLANG_CHECK(verifyBodyNode(&returnNode, problem));
    defer.children = makeConstArrayView(&returnOfDefer, 1);
    SLANG_CHECK(!verifyBodyNode(&loopAroundDefer, problem));

    // A `Discard` holds nothing.
    //
    BodyNode discard;
    discard.nodeClass = BodyNodeClass::Discard;
    SLANG_CHECK(verifyBodyNode(&discard, problem));
    discard.children = makeConstArrayView(&returnOfDefer, 1);
    SLANG_CHECK(!verifyBodyNode(&discard, problem));
}

// The test `bodyVerifierChecksSwizzlesAndBufferElements` checks what `verifyBodyNode`
// asks of a `Swizzle` and of a `BufferElement`. A vector type and a structured buffer
// type refer to structs of the core module, so the test takes well-formed nodes from
// the body of a checked function, and changes copies of them.
//
SLANG_UNIT_TEST(bodyVerifierChecksSwizzlesAndBufferElements, NoRenderApi)
{
    CheckedText checked(
        UnownedStringSlice("param rw : RWStructuredBuffer<Float>; "
                           "func f(v: float3, k: Int) { let a = v.xy; let b = rw[k]; }"));
    SLANG_CHECK_ABORT(checked.findProblem().getLength() == 0);
    const BodyNode* const body = findBodyOfF(checked);
    SLANG_CHECK_ABORT(body != nullptr);
    const BodyNode* const swizzle = findNodeOfClass(body, BodyNodeClass::Swizzle);
    SLANG_CHECK_ABORT(swizzle != nullptr);
    const BodyNode* const bufferElement = findNodeOfClass(body, BodyNodeClass::BufferElement);
    SLANG_CHECK_ABORT(bufferElement != nullptr);
    ValueTable& values = checked.compileScope.values;
    StringBuilder problem;

    // A `Swizzle` holds its vector, and then two to four constants.
    //
    const BodyNode* const vector = swizzle->children[0];
    const BodyNode* const position = swizzle->children[1];
    const BodyNode* const partsWithOnePosition[] = {vector, position};
    const BodyNode* const partsWithFivePositions[] =
        {vector, position, position, position, position, position};
    BodyNode changedSwizzle = *swizzle;
    SLANG_CHECK(verifyBodyNode(swizzle, problem));
    changedSwizzle.children = makeConstArrayView(partsWithOnePosition, 2);
    SLANG_CHECK(!verifyBodyNode(&changedSwizzle, problem));
    changedSwizzle.children = makeConstArrayView(partsWithFivePositions, 6);
    SLANG_CHECK(!verifyBodyNode(&changedSwizzle, problem));

    // Each constant is an integer that is the position of an element of the vector,
    // which has three elements here.
    //
    BodyNode changedPosition = *position;
    const BodyNode* const partsWithChangedPosition[] = {vector, position, &changedPosition};
    const BodyNode* const partsWithVectorAsPosition[] = {vector, position, vector};
    changedSwizzle.children = makeConstArrayView(partsWithChangedPosition, 3);
    changedPosition.value = values.getIntValue(position->classifier, 2);
    SLANG_CHECK(verifyBodyNode(&changedSwizzle, problem));
    changedPosition.value = values.getIntValue(position->classifier, 3);
    SLANG_CHECK(!verifyBodyNode(&changedSwizzle, problem));
    changedPosition.value = values.getIntValue(position->classifier, -1);
    SLANG_CHECK(!verifyBodyNode(&changedSwizzle, problem));
    changedSwizzle.children = makeConstArrayView(partsWithVectorAsPosition, 3);
    SLANG_CHECK(!verifyBodyNode(&changedSwizzle, problem));

    // A `BufferElement` holds a buffer and an index, each a value, and it has the
    // element type of the buffer. The index of this one is a `Read` of the place of the
    // parameter `k`.
    //
    const BodyNode* const buffer = bufferElement->children[0];
    const BodyNode* const index = bufferElement->children[1];
    SLANG_CHECK_ABORT(index->nodeClass == BodyNodeClass::Read);
    const BodyNode* const partsWithVectorAsBuffer[] = {vector, index};
    const BodyNode* const partsWithPlaceAsIndex[] = {buffer, index->children[0]};
    BodyNode changedBufferElement = *bufferElement;
    SLANG_CHECK(verifyBodyNode(bufferElement, problem));
    changedBufferElement.classifier = index->classifier;
    SLANG_CHECK(!verifyBodyNode(&changedBufferElement, problem));
    changedBufferElement.classifier = bufferElement->classifier;
    changedBufferElement.children = makeConstArrayView(partsWithVectorAsBuffer, 2);
    SLANG_CHECK(!verifyBodyNode(&changedBufferElement, problem));
    changedBufferElement.children = makeConstArrayView(partsWithPlaceAsIndex, 2);
    SLANG_CHECK(!verifyBodyNode(&changedBufferElement, problem));
}

// The test `bodyVerifierChecksParameterGroupElements` checks what `verifyBodyNode` asks
// of a `ParameterGroupElement`. A parameter group type refers to a struct of the core
// module, so the test takes a well-formed node from the body of a checked function, and
// changes copies of it.
//
SLANG_UNIT_TEST(bodyVerifierChecksParameterGroupElements, NoRenderApi)
{
    CheckedText checked(
        UnownedStringSlice("param c : ConstantBuffer<Int>; func f() { let a : Int = c; }"));
    SLANG_CHECK_ABORT(checked.findProblem().getLength() == 0);
    const BodyNode* const body = findBodyOfF(checked);
    SLANG_CHECK_ABORT(body != nullptr);
    const BodyNode* const element = findNodeOfClass(body, BodyNodeClass::ParameterGroupElement);
    SLANG_CHECK_ABORT(element != nullptr);
    StringBuilder problem;
    SLANG_CHECK(verifyBodyNode(element, problem));

    // A `ParameterGroupElement` holds its parameter group, which is a value of a
    // parameter group type: here a `Read` of the place of the program parameter `c`.
    // The initial value of `a` is a `Read` of the element, which is a value of the type
    // `Int`, and that type has not the form of a parameter group type.
    //
    const BodyNode* const parameterGroup = element->children[0];
    SLANG_CHECK_ABORT(parameterGroup->nodeClass == BodyNodeClass::Read);
    const BodyNode* const readOfElement = findNodeOfClass(body, BodyNodeClass::Read);
    SLANG_CHECK_ABORT(readOfElement != nullptr);
    SLANG_CHECK_ABORT(readOfElement->children[0] == element);
    const BodyNode* const partsWithPlaceAsGroup[] = {parameterGroup->children[0]};
    const BodyNode* const partsWithTwoGroups[] = {parameterGroup, parameterGroup};
    const BodyNode* const partsWithIntAsGroup[] = {readOfElement};
    BodyNode changedElement = *element;
    changedElement.children = makeConstArrayView(partsWithPlaceAsGroup, 1);
    SLANG_CHECK(!verifyBodyNode(&changedElement, problem));
    changedElement.children = makeConstArrayView(partsWithTwoGroups, 2);
    SLANG_CHECK(!verifyBodyNode(&changedElement, problem));
    changedElement.children = makeConstArrayView(partsWithIntAsGroup, 1);
    SLANG_CHECK(!verifyBodyNode(&changedElement, problem));

    // It has the element type of the parameter group, and it is a place that allows
    // reading alone.
    //
    changedElement = *element;
    changedElement.classifier = parameterGroup->classifier;
    SLANG_CHECK(!verifyBodyNode(&changedElement, problem));
    changedElement = *element;
    changedElement.accesses = AccessSet(Access::Everything);
    SLANG_CHECK(!verifyBodyNode(&changedElement, problem));
    changedElement = *element;
    changedElement.isPlace = false;
    changedElement.accesses = AccessSet(0);
    SLANG_CHECK(!verifyBodyNode(&changedElement, problem));
}

// The test `bodyVerifierChecksErrorHandling` checks that `verifyBodyNode` rejects a
// `Try`, a `Throw`, a `DoCatch` and a `CatchClause` that lack what `hir.md` gives them,
// a call of a function that throws that no `Try` holds, and a thrown error that leaves
// a `Defer`. The checker creates no such node, so the test builds each node by hand.
//
SLANG_UNIT_TEST(bodyVerifierChecksErrorHandling, NoRenderApi)
{
    MemoryArena arena(16 * 1024);
    ValueTable values(arena);
    StringBuilder problem;

    // The callee is a function that takes nothing, returns nothing, and has the unit
    // type as its error type, which the verifier accepts because it asks nothing of
    // an error type. The value of the callee stands in for a reference to a function,
    // which the verifier does not check.
    //
    const Value* const unitType = values.getUnitType();
    const Value* const funcType =
        values.getFuncType(ConstArrayView<FuncTypeParamDesc>(), unitType, unitType);
    BodyNode callee;
    callee.nodeClass = BodyNodeClass::ValueExpr;
    callee.value = unitType;
    callee.classifier = funcType;
    const BodyNode* const calleeOfCall = &callee;
    BodyNode call;
    call.nodeClass = BodyNodeClass::Call;
    call.classifier = unitType;
    call.children = makeConstArrayView(&calleeOfCall, 1);

    // The node that holds a call of a function that throws is a `Try`, which has the
    // type of the call.
    //
    const BodyNode* const callOfTry = &call;
    BodyNode tryExpr;
    tryExpr.nodeClass = BodyNodeClass::Try;
    tryExpr.classifier = unitType;
    tryExpr.children = makeConstArrayView(&callOfTry, 1);
    BodyNode exprStmt;
    exprStmt.nodeClass = BodyNodeClass::ExprStmt;
    const BodyNode* const tryOfStmt = &tryExpr;
    exprStmt.children = makeConstArrayView(&tryOfStmt, 1);
    SLANG_CHECK(!verifyBodyNode(&call, problem));
    SLANG_CHECK(verifyBodyNode(&exprStmt, problem));
    exprStmt.children = makeConstArrayView(&callOfTry, 1);
    SLANG_CHECK(!verifyBodyNode(&exprStmt, problem));
    exprStmt.children = makeConstArrayView(&tryOfStmt, 1);
    tryExpr.classifier = funcType;
    SLANG_CHECK(!verifyBodyNode(&exprStmt, problem));
    tryExpr.classifier = unitType;

    // A `Try` holds a call of a function that throws, and nothing else.
    //
    BodyNode errorExpr;
    errorExpr.nodeClass = BodyNodeClass::ErrorExpr;
    errorExpr.classifier = values.getErrorValue();
    const BodyNode* const errorOfTry = &errorExpr;
    tryExpr.children = makeConstArrayView(&errorOfTry, 1);
    SLANG_CHECK(!verifyBodyNode(&exprStmt, problem));
    tryExpr.children = makeConstArrayView(&callOfTry, 1);

    // A `DoCatch` holds a statement and then at least one `CatchClause`.
    //
    BodyNode block;
    block.nodeClass = BodyNodeClass::BlockStmt;
    const BodyNode* const statementOfClause = &block;
    BodyNode clause;
    clause.nodeClass = BodyNodeClass::CatchClause;
    clause.children = makeConstArrayView(&statementOfClause, 1);
    const BodyNode* const partsOfDoCatch[] = {&exprStmt, &clause};
    BodyNode doCatch;
    doCatch.nodeClass = BodyNodeClass::DoCatch;
    doCatch.children = makeConstArrayView(partsOfDoCatch, 2);
    SLANG_CHECK(verifyBodyNode(&doCatch, problem));
    doCatch.children = makeConstArrayView(partsOfDoCatch, 1);
    SLANG_CHECK(!verifyBodyNode(&doCatch, problem));
    doCatch.children = makeConstArrayView(partsOfDoCatch, 2);

    // A `CatchClause` has a variable exactly when it has a type: the verifier rejects
    // a type without a variable and a variable without a type, and accepts both
    // together.
    //
    DeclBinding variableOfClause;
    DeclContent contentOfVariable;
    contentOfVariable.contentClass = DeclContentClass::LocalBinding;
    contentOfVariable.binding = &variableOfClause;
    variableOfClause.content = &contentOfVariable;
    clause.classifier = unitType;
    SLANG_CHECK(!verifyBodyNode(&doCatch, problem));
    clause.classifier = nullptr;
    clause.binding = &variableOfClause;
    SLANG_CHECK(!verifyBodyNode(&doCatch, problem));
    clause.classifier = unitType;
    SLANG_CHECK(verifyBodyNode(&doCatch, problem));
    clause.classifier = nullptr;
    clause.binding = nullptr;

    // A `Throw` holds one expression, which is a value.
    //
    BodyNode thrownError;
    thrownError.nodeClass = BodyNodeClass::ValueExpr;
    thrownError.value = unitType;
    thrownError.classifier = unitType;
    const BodyNode* const thrownErrorOfThrow = &thrownError;
    BodyNode throwStmt;
    throwStmt.nodeClass = BodyNodeClass::Throw;
    throwStmt.children = makeConstArrayView(&thrownErrorOfThrow, 1);
    SLANG_CHECK(verifyBodyNode(&throwStmt, problem));
    throwStmt.children = makeConstArrayView(&thrownErrorOfThrow, 0);
    SLANG_CHECK(!verifyBodyNode(&throwStmt, problem));
    throwStmt.children = makeConstArrayView(&thrownErrorOfThrow, 1);

    // A thrown error cannot leave a `Defer`: a `DoCatch` beneath the `Defer` takes
    // the thrown error of a `Try` or of a `Throw` beneath the `Defer`.
    //
    const BodyNode* const tryStatementOfDefer[] = {&exprStmt};
    const BodyNode* const doCatchOfDefer[] = {&doCatch};
    BodyNode defer;
    defer.nodeClass = BodyNodeClass::Defer;
    defer.children = makeConstArrayView(tryStatementOfDefer, 1);
    SLANG_CHECK(!verifyBodyNode(&defer, problem));
    defer.children = makeConstArrayView(doCatchOfDefer, 1);
    SLANG_CHECK(verifyBodyNode(&defer, problem));

    const BodyNode* const throwOfDefer[] = {&throwStmt};
    defer.children = makeConstArrayView(throwOfDefer, 1);
    SLANG_CHECK(!verifyBodyNode(&defer, problem));
    const BodyNode* const partsOfDoCatchOfThrow[] = {&throwStmt, &clause};
    BodyNode doCatchOfThrow;
    doCatchOfThrow.nodeClass = BodyNodeClass::DoCatch;
    doCatchOfThrow.children = makeConstArrayView(partsOfDoCatchOfThrow, 2);
    const BodyNode* const doCatchOfThrowOfDefer[] = {&doCatchOfThrow};
    defer.children = makeConstArrayView(doCatchOfThrowOfDefer, 1);
    SLANG_CHECK(verifyBodyNode(&defer, problem));

    // A thrown error whose type has an error is not held to that rule.
    //
    throwStmt.children = makeConstArrayView(&errorOfTry, 1);
    defer.children = makeConstArrayView(throwOfDefer, 1);
    SLANG_CHECK(verifyBodyNode(&defer, problem));
}

//
// # The Stage Attributes of an Entry Point
//

// The test `stageAttributesAreReadFromEntryPoint` checks what `readStageAttributes`
// reads from the attributes `[shader(...)]` and `[numthreads(...)]` of an entry point.
// It also checks that the function reports an attribute of either name whose arguments
// it cannot read, and each further attribute of a name, as not supported yet, with one
// report for each such attribute.
//
SLANG_UNIT_TEST(stageAttributesAreReadFromEntryPoint, NoRenderApi)
{
    // An entry point can have either attribute, both, or neither, and the function
    // judges no other attribute.
    //
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "entry_point main() {}",
        "shader:- numthreads:- ids:");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[shader(\"fragment\")] entry_point main() {}",
        "shader:fragment numthreads:- ids:");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[numthreads(4, 2, 1)] entry_point main() {}",
        "shader:- numthreads:4,2,1 ids:");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[other(3)] [shader(\"compute\")] [numthreads(4, 2, 1)] entry_point main() {}",
        "shader:compute numthreads:4,2,1 ids:");

    // The function does not judge whether the language has a stage of the name.
    //
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[shader(\"nostage\")] entry_point main() {}",
        "shader:nostage numthreads:- ids:");

    // The arguments of `[shader(...)]` are one string literal that is not empty and has
    // no escape.
    //
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[shader] entry_point main() {}",
        "shader:? numthreads:- ids:31431");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[shader(compute)] entry_point main() {}",
        "shader:? numthreads:- ids:31431");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[shader(\"\")] entry_point main() {}",
        "shader:? numthreads:- ids:31431");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[shader(\"compute\", \"fragment\")] entry_point main() {}",
        "shader:? numthreads:- ids:31431");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[shader(\"com\\npute\")] entry_point main() {}",
        "shader:? numthreads:- ids:31431");

    // The first attribute `[shader(...)]` is the one that counts, and each further one
    // has a report of its own, whether or not the function could read the first.
    //
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[shader(\"compute\")] [shader(\"fragment\")] entry_point main() {}",
        "shader:compute numthreads:- ids:31431");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[shader(compute)] [shader(\"fragment\")] entry_point main() {}",
        "shader:? numthreads:- ids:31431 31431");

    // The arguments of `[numthreads(...)]` are one to three integer literals without a
    // suffix, each with a value from 1 to 2147483647. A thread group has one thread
    // along an axis for which the attribute has no argument.
    //
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[numthreads(0x10, 1, 2147483647)] entry_point main() {}",
        "shader:- numthreads:16,1,2147483647 ids:");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[numthreads(4, 2)] entry_point main() {}",
        "shader:- numthreads:4,2,1 ids:");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[numthreads(4)] entry_point main() {}",
        "shader:- numthreads:4,1,1 ids:");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[numthreads()] entry_point main() {}",
        "shader:- numthreads:- ids:31431");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[numthreads(4, 2, 1, 1)] entry_point main() {}",
        "shader:- numthreads:- ids:31431");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[numthreads(4, 0, 1)] entry_point main() {}",
        "shader:- numthreads:- ids:31431");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[numthreads(4, 2, 1u)] entry_point main() {}",
        "shader:- numthreads:- ids:31431");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[numthreads(2147483648, 2, 1)] entry_point main() {}",
        "shader:- numthreads:- ids:31431");
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[numthreads(4, \"two\", 1)] entry_point main() {}",
        "shader:- numthreads:- ids:31431");

    // The first attribute `[numthreads(...)]` is the one that counts as well.
    //
    SLANG_CHECK_RENDERING(
        renderStageAttributesOfMain,
        "[numthreads(4, 2, 1)] [numthreads(8, 8, 8)] entry_point main() {}",
        "shader:- numthreads:4,2,1 ids:31431");
}

// The test `systemValueAndUniformRateAreReadFromParameter` checks what
// `readSystemValueAttribute` reads from the attribute `[SystemValue(...)]` of a
// parameter of an entry point, and what `hasUniformRate` says about the parameter. It
// also checks that the first function reports an attribute whose arguments it cannot
// read, and each further attribute, as not supported yet.
//
SLANG_UNIT_TEST(systemValueAndUniformRateAreReadFromParameter, NoRenderApi)
{
    // A parameter can have the attribute, the rate modifier, both, or neither.
    //
    SLANG_CHECK_RENDERING(
        renderFirstParameterOfMain,
        "entry_point main(p : Int) {}",
        "value:- index:- uniform:no ids:");
    SLANG_CHECK_RENDERING(
        renderFirstParameterOfMain,
        "entry_point main([SystemValue(\"DispatchThreadID\")] p : Int) {}",
        "value:DispatchThreadID index:- uniform:no ids:");
    SLANG_CHECK_RENDERING(
        renderFirstParameterOfMain,
        "entry_point main(@Uniform p : Int) {}",
        "value:- index:- uniform:yes ids:");
    SLANG_CHECK_RENDERING(
        renderFirstParameterOfMain,
        "entry_point main([SystemValue(\"Target\", 2)] @Uniform p : Int) {}",
        "value:Target index:2 uniform:yes ids:");

    // The function does not judge whether a pipeline has a system value of the name,
    // and an index can be zero.
    //
    SLANG_CHECK_RENDERING(
        renderFirstParameterOfMain,
        "entry_point main([SystemValue(\"NoSuchValue\", 0)] p : Int) {}",
        "value:NoSuchValue index:0 uniform:no ids:");

    // The arguments are a string literal that is not empty and has no escape, and after
    // it at most one integer literal without a suffix, from 0 to 2147483647.
    //
    SLANG_CHECK_RENDERING(
        renderFirstParameterOfMain,
        "entry_point main([SystemValue] p : Int) {}",
        "value:? index:- uniform:no ids:31431");
    SLANG_CHECK_RENDERING(
        renderFirstParameterOfMain,
        "entry_point main([SystemValue(Target)] p : Int) {}",
        "value:? index:- uniform:no ids:31431");
    SLANG_CHECK_RENDERING(
        renderFirstParameterOfMain,
        "entry_point main([SystemValue(\"\")] p : Int) {}",
        "value:? index:- uniform:no ids:31431");
    SLANG_CHECK_RENDERING(
        renderFirstParameterOfMain,
        "entry_point main([SystemValue(\"Tar\\nget\")] p : Int) {}",
        "value:? index:- uniform:no ids:31431");
    SLANG_CHECK_RENDERING(
        renderFirstParameterOfMain,
        "entry_point main([SystemValue(\"Target\", 1u)] p : Int) {}",
        "value:? index:- uniform:no ids:31431");
    SLANG_CHECK_RENDERING(
        renderFirstParameterOfMain,
        "entry_point main([SystemValue(\"Target\", 2147483648)] p : Int) {}",
        "value:? index:- uniform:no ids:31431");
    SLANG_CHECK_RENDERING(
        renderFirstParameterOfMain,
        "entry_point main([SystemValue(\"Target\", 1, 2)] p : Int) {}",
        "value:? index:- uniform:no ids:31431");

    // The first attribute is the one that counts, and each further one has a report of
    // its own.
    //
    SLANG_CHECK_RENDERING(
        renderFirstParameterOfMain,
        "entry_point main([SystemValue(\"A\")] [SystemValue(\"B\")] p : Int) {}",
        "value:A index:- uniform:no ids:31431");
}
