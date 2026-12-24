// unit-test-parser.cpp

//
// This file tests the parser of the remastered front end, through `parseModule` and
// `parseSourceUnit`, which `slang-remastered-parser.h` declares.
//
// Most checks parse a text and compare the dump of a part of its syntax tree, or its
// diagnostics, with a string that the check states. `slang-remastered-cst-dump.h`
// describes the dump. The section "Rendering What the Parser Makes of a Text" holds the
// functions that render one aspect of what the parser makes of a text as such a string,
// and the comment on each function gives the form of its string. Each of them renders
// through `renderSourceUnit`, which returns the problem that `verifySyntaxTree` finds in
// the tree in place of what was asked for. A check that uses one of them is therefore
// also a check that the tree has the properties that `verifySyntaxTree` checks.
//
// The sections after that one hold the tests, grouped by what they parse: source units
// and modifiers, declarations, terms, and statements. The last three sections hold the
// tests of the rules about keywords, of the limits on nesting, and of what the parser
// does with a syntax error.
//
// A check names a diagnostic by its diagnostic ID. The tests use the following IDs:
//
// | ID    | Diagnostic                                               |
// |-------|----------------------------------------------------------|
// | 10020 | Unmatched closing bracket, which the lexer reports       |
// | 20001 | Unexpected token, where the grammar requires another     |
// | 20003 | Unexpected token, where the grammar requires none        |
// | 20028 | `let` or `var` before the variable of a `for`-`in` loop  |
// | 20102 | Body after the `;` of a function                         |
// | 20200 | Two infix operators that need parentheses                |
// | 20201 | Operator with the wrong fixity for its place             |
// | 20202 | No operator of that spelling with that fixity            |
// | 20203 | Empty declaration                                        |
// | 20204 | Empty statement                                          |
// | 20205 | Space before a generic parameters or arguments clause    |
// | 20206 | Space after the `@` of a rate modifier                   |
// | 20207 | Assignment where an expression is expected               |
// | 20208 | Tuple term of one element                                |
// | 20209 | Member named by a number                                 |
// | 20210 | Postfix `?`                                              |
// | 20211 | Misplaced declaration of the head of a source unit       |
// | 20212 | More than one attribute in a pair of brackets            |
// | 20213 | `_` where a term is expected                             |
// | 20214 | `$` or `$$`                                              |
// | 20215 | Mixed forms of enum case                                 |
// | 20216 | Construct nested too deeply                              |
// | 20217 | Conditional that needs parentheses                       |
// | 20218 | Tuple pattern of one element                             |
// | 30102 | Declaration where none is allowed                        |
// | 39999 | `case` or `default` not directly in a `switch` body      |
//

#include "slang-remastered/front-end-unit-test/unit-test-support.h"
#include "slang-remastered/front-end/cst/slang-remastered-cst-dump.h"
#include "slang-remastered/front-end/cst/slang-remastered-cst-verifier.h"
#include "slang-remastered/front-end/parser/slang-remastered-parser.h"
#include "unit-test/slang-unit-test.h"

using namespace SlangRemastered;
using namespace SlangRemasteredUnitTest;

namespace
{

//
// # Rendering What the Parser Makes of a Text
//

/// Render the dump of each node of `nodes`, on one line, with a space between two
/// dumps. `tree` is the tree that holds the nodes.
///
String renderNodes(const SyntaxTree& tree, CSTList<CSTNode> nodes)
{
    StringBuilder builder;
    for (Index index = 0; index < nodes.getCount(); ++index)
    {
        if (index > 0)
            builder.appendChar(' ');
        dumpCSTNode(nodes[index], *tree.tokenList, CSTDumpOptions(), builder);
    }
    return builder.produceString();
}

/// A function that renders one aspect of a module that the parser has parsed.
///
using ModuleRenderer = String (*)(const ParsedModule& parsed);

/// Parse the module of one source unit whose text is `text`, and render it with
/// `render`.
///
/// When `verifySyntaxTree` finds a problem in the tree of the source unit, the result
/// is that problem, as `ParsedModule::findProblem` gives it, and not what `render`
/// renders.
///
String renderSourceUnit(UnownedStringSlice text, ModuleRenderer render)
{
    const ParsedModule parsed(text);
    const String problem = parsed.findProblem();
    if (problem.getLength() > 0)
        return problem;
    return render(parsed);
}

/// Render the declarations of the source unit whose text is `text`, as `renderNodes`
/// renders nodes.
///
String renderDeclarations(UnownedStringSlice text)
{
    return renderSourceUnit(
        text,
        [](const ParsedModule& parsed) -> String
        {
            const SyntaxTree& tree = parsed.getTree();
            return renderNodes(tree, tree.root->declarations.asNodes());
        });
}

/// Get the text of a source unit that holds one function, whose body holds the
/// statements `statements`.
///
String wrapStatementsInFunction(UnownedStringSlice statements)
{
    StringBuilder builder;
    builder << "func wrapper() {\n" << statements << "\n}";
    return builder.produceString();
}

/// Render the statements `text`, parsed as the body of a function, as `renderNodes`
/// renders nodes.
///
String renderStatements(UnownedStringSlice text)
{
    return renderSourceUnit(
        wrapStatementsInFunction(text).getUnownedSlice(),
        [](const ParsedModule& parsed) -> String
        {
            // When `text` has a syntax error, the wrapped text can be something other
            // than one function with a body. A check that expects statements then
            // fails on the string that says so.
            //
            const SyntaxTree& tree = parsed.getTree();
            if (tree.root->declarations.getCount() != 1)
                return "NOT ONE DECLARATION";
            const CSTFunctionDeclaration* function =
                as<CSTFunctionDeclaration>(tree.root->declarations[0]);
            if (function == nullptr || function->body == nullptr)
                return "NOT A FUNCTION WITH A BODY";
            return renderNodes(tree, function->body->statements.asNodes());
        });
}

/// Get the text of a source unit that holds one variable declaration, whose initial
/// value is the term `term`.
///
String wrapTermInVariable(UnownedStringSlice term)
{
    StringBuilder builder;
    builder << "let wrapper = " << term << ";";
    return builder.produceString();
}

/// Render the term `text`, parsed as the initial value of a variable, as its dump on
/// one line.
///
String renderTerm(UnownedStringSlice text)
{
    return renderSourceUnit(
        wrapTermInVariable(text).getUnownedSlice(),
        [](const ParsedModule& parsed) -> String
        {
            // As in `renderStatements`, a syntax error in `text` can change what the
            // wrapped text is.
            //
            const SyntaxTree& tree = parsed.getTree();
            if (tree.root->declarations.getCount() != 1)
                return "NOT ONE DECLARATION";
            const CSTVariableDeclaration* variable =
                as<CSTVariableDeclaration>(tree.root->declarations[0]);
            if (variable == nullptr || variable->initialValue == nullptr)
                return "NOT A VARIABLE WITH AN INITIAL VALUE";
            StringBuilder builder;
            dumpCSTNode(variable->initialValue->value, *tree.tokenList, CSTDumpOptions(), builder);
            return builder.produceString();
        });
}

/// Get the diagnostic IDs of the diagnostics that the lexer and the parser report for
/// the source unit whose text is `text`, as `getDiagnosticIDs` of `unit-test-support.h`
/// gives them.
///
String getDiagnosticIDsOfSourceUnit(UnownedStringSlice text)
{
    return renderSourceUnit(
        text,
        [](const ParsedModule& parsed) -> String { return getDiagnosticIDs(parsed.sink); });
}

/// Get the diagnostic IDs for the statements `text`, parsed as the body of a function.
///
String getDiagnosticIDsOfStatements(UnownedStringSlice text)
{
    return getDiagnosticIDsOfSourceUnit(wrapStatementsInFunction(text).getUnownedSlice());
}

/// Get the diagnostic IDs for the term `text`, parsed as the initial value of a
/// variable.
///
String getDiagnosticIDsOfTerm(UnownedStringSlice text)
{
    return getDiagnosticIDsOfSourceUnit(wrapTermInVariable(text).getUnownedSlice());
}

/// Render the skipped ranges of the tree of the source unit whose text is `text`: the
/// spellings of the tokens of each range with a space between two of them, and ` | `
/// between two ranges.
///
String renderSkippedRanges(UnownedStringSlice text)
{
    return renderSourceUnit(
        text,
        [](const ParsedModule& parsed) -> String
        {
            const SyntaxTree& tree = parsed.getTree();
            StringBuilder builder;
            for (const SkippedTokenRange& range : tree.skippedRanges)
            {
                if (builder.getLength() > 0)
                    builder << " | ";
                for (TokenIndex tokenIndex = range.firstToken; tokenIndex <= range.lastToken;
                     ++tokenIndex)
                {
                    if (tokenIndex > range.firstToken)
                        builder.appendChar(' ');
                    builder.append(tree.tokenList->tokens[tokenIndex].getSpelling());
                }
            }
            return builder.produceString();
        });
}

/// Render the mixed-position uses of the source unit whose text is `text`: for each
/// use, the spelling of its token, a colon, and `keyword` or `name` for what the
/// parser took the token as, with a space between two uses.
///
String renderMixedPositionUses(UnownedStringSlice text)
{
    return renderSourceUnit(
        text,
        [](const ParsedModule& parsed) -> String
        {
            StringBuilder builder;
            for (const MixedPositionUse& use : parsed.sourceUnits[0].mixedPositionUses)
            {
                if (builder.getLength() > 0)
                    builder.appendChar(' ');
                builder.append(parsed.tokenLists[0].tokens[use.token].getSpelling());
                builder.append(use.wasTakenAsKeyword ? ":keyword" : ":name");
            }
            return builder.produceString();
        });
}

/// Get the text that holds `count` copies of `opening`, then `core`, and then `count`
/// copies of `closing`.
///
String nestText(const char* opening, const char* core, const char* closing, Index count)
{
    StringBuilder builder;
    for (Index index = 0; index < count; ++index)
        builder << opening;
    builder << core;
    for (Index index = 0; index < count; ++index)
        builder << closing;
    return builder.produceString();
}

} // namespace

//
// # Source Units and Modifiers
//

// The test `parserParsesHeadOfSourceUnit` checks the four declarations of the head of a
// source unit, and that the parser reports one that stands out of the order that the
// grammar gives them, or outside module scope, and still parses it.
//
SLANG_UNIT_TEST(parserParsesHeadOfSourceUnit, NoRenderApi)
{
    SLANG_CHECK_RENDERING(renderDeclarations, "", "");
    SLANG_CHECK_RENDERING(renderDeclarations, "module m;", "(ModuleDeclaration name:m)");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "implementing m.n;",
        "(ImplementingDeclaration moduleReference:(ModuleNameReference name:m.n))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "include \"a/b\";",
        "(IncludeDeclaration moduleReference:(ModulePathReference path:\"a/b\"))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "include a.b;",
        "(IncludeDeclaration moduleReference:(ModuleNameReference name:a.b))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "import a.b;",
        "(ImportDeclaration moduleReference:(ModuleNameReference name:a.b))");

    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfSourceUnit,
        "module m; include a; import b; func f();",
        "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "import b; import c;", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "func f(); module m;", "20211");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "import a; include b;", "20211");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "include a; module m;", "20211");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "struct S { import a; }", "20211");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "module a; module b;", "20211");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "module a; implementing b;", "20211");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func f(); module m;",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause))) (ModuleDeclaration name:m)");
}

// The test `parserParsesModuleOfOneSourceUnit` checks `parseSourceUnit`, which parses a
// token list as the one source unit of a module.
//
SLANG_UNIT_TEST(parserParsesModuleOfOneSourceUnit, NoRenderApi)
{
    // `ParsedModule` lexes the text, and we parse its token list a second time, with
    // an arena and a sink of our own.
    //
    ParsedModule lexed(UnownedStringSlice::fromLiteral("func f() { return this; }"));
    const size_t arenaBlockSize = 4096;
    MemoryArena arena(arenaBlockSize);
    DiagnosticSink sink;
    sink.init(&lexed.sourceManager, nullptr);

    const ParsedSourceUnit sourceUnit = parseSourceUnit(lexed.tokenLists[0], arena, &sink);
    StringBuilder problem;
    SLANG_CHECK(verifySyntaxTree(sourceUnit.tree, problem));
    SLANG_CHECK(sink.getErrorCount() == 0);
    checkEqual(
        renderNodes(sourceUnit.tree, sourceUnit.tree.root->declarations.asNodes()),
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)) body:(BlockStatement "
        "statements:[(ReturnStatement value:(KeywordTerm keyword:this))]))",
        "the declarations of the source unit",
        __FILE__,
        __LINE__);
}

// The test `parserParsesModifiers` checks the three forms of modifier: an attribute, a
// rate modifier, and a keyword.
//
SLANG_UNIT_TEST(parserParsesModifiers, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "public static func f();",
        "(FunctionDeclaration modifiers:[(VisibilityModifier keyword:public) "
        "(StaticModifier)] name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "[A] [B.C(1, x)] func f();",
        "(FunctionDeclaration modifiers:[(Attribute name:A) (Attribute name:B.C "
        "arguments:(AttributeArgumentsClause arguments:[(PositionalArgument "
        "value:(LiteralTerm literal:1)) (PositionalArgument value:(NameTerm name:x))]))] "
        "name:f signature:(FunctionSignature parameters:(ParametersClause)))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "@uniform var x : int;",
        "(VariableDeclaration modifiers:[(RateModifier name:uniform)] "
        "variableKeyword:var name:x typeAscription:(TypeAscriptionClause type:(NameTerm "
        "name:int)))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "prefix func -(a : int) -> int;",
        "(FunctionDeclaration modifiers:[(FixityModifier keyword:prefix)] name:- "
        "signature:(FunctionSignature parameters:(ParametersClause "
        "parameters:[(ParameterDeclaration name:a typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:int)))]) resultType:(ResultTypeClause type:(NameTerm "
        "name:int))))");

    // A pair of brackets holds one attribute, and the `@` of a rate modifier touches
    // its name, as a prefix operator touches its operand.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "[A, B] func f();", "20212");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "@ uniform var x : int;", "20206");
}

//
// # Declarations
//

// The test `parserParsesFunctionDeclarations` checks function declarations and entry
// point declarations: the parts of a function signature, and the two ways in which
// such a declaration ends.
//
SLANG_UNIT_TEST(parserParsesFunctionDeclarations, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func f();",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func f(a : int, label b : float = 1.0) -> int { }",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration name:a "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int))) "
        "(ParameterDeclaration externalLabel:label name:b "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:float)) "
        "defaultValue:(DefaultValueClause value:(LiteralTerm literal:1.0)))]) "
        "resultType:(ResultTypeClause type:(NameTerm name:int))) body:(BlockStatement))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func f<T>(a : T) throws E -> T where T : I;",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "genericParameters:(GenericParametersClause parameters:[(GenericTypeParameter "
        "name:T)]) parameters:(ParametersClause parameters:[(ParameterDeclaration name:a "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:T)))]) "
        "effects:[(ThrowsClause errorType:(NameTerm name:E))] "
        "resultType:(ResultTypeClause type:(NameTerm name:T)) requirements:[(WhereClause "
        "proposition:(ConformanceProposition subject:(NameTerm name:T) type:(NameTerm "
        "name:I)))]))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "entry_point main() { }",
        "(EntryPointDeclaration name:main signature:(FunctionSignature "
        "parameters:(ParametersClause)) body:(BlockStatement))");

    // The name of a function can be an operator, whatever its fixity.
    //
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func +(a : T, b : T) -> T;",
        "(FunctionDeclaration name:+ signature:(FunctionSignature "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration name:a "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:T))) "
        "(ParameterDeclaration name:b typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:T)))]) resultType:(ResultTypeClause type:(NameTerm "
        "name:T))))");

    // A function that ends with a `;` has no body. A block directly after that `;` is
    // most likely the body that the `;` cut off, so the parser reports the block.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "func f() { }", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "func f();\n{ }", "20102");

    // Where the source text ends before a declaration does, the tree holds a missing
    // node for each construct that the grammar requires and the text lacks.
    //
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func f",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause missing)))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "func f", "20001");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "func (a : int);", "20001");

    // The term after the `->` of a signature is a type, so an `=` after it is an
    // unexpected token, and not an attempt to assign inside an expression.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "func f() -> Int = 3;", "20001");
}

// The test `parserParsesVariableDeclarations` checks the declarations of variables and
// of program parameters.
//
SLANG_UNIT_TEST(parserParsesVariableDeclarations, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "let x = 1;",
        "(VariableDeclaration variableKeyword:let name:x "
        "initialValue:(InitialValueClause value:(LiteralTerm literal:1)))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "var y : int;",
        "(VariableDeclaration variableKeyword:var name:y "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int)))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "var z : int = 2;",
        "(VariableDeclaration variableKeyword:var name:z "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int)) "
        "initialValue:(InitialValueClause value:(LiteralTerm literal:2)))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "param p : Texture;",
        "(ProgramParameterDeclaration name:p typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:Texture)))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "let x = 1", "20001");
}

// The test `parserParsesTypeDeclarations` checks the declarations of types and of
// extensions, and the declarations of the members that are not functions or variables:
// constructors, subscripts, properties, and their accessors.
//
SLANG_UNIT_TEST(parserParsesTypeDeclarations, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "struct S : I, J { var a : int; }",
        "(StructDeclaration name:S bases:(BasesClause bases:[(NameTerm name:I) (NameTerm "
        "name:J)]) body:(DeclarationBody declarations:[(VariableDeclaration "
        "variableKeyword:var name:a typeAscription:(TypeAscriptionClause type:(NameTerm "
        "name:int)))]))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "interface I { associatedtype T : J; func f(); }",
        "(InterfaceDeclaration name:I body:(DeclarationBody "
        "declarations:[(AssociatedTypeDeclaration name:T bases:(BasesClause "
        "bases:[(NameTerm name:J)])) (FunctionDeclaration name:f "
        "signature:(FunctionSignature parameters:(ParametersClause)))]))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "extension S : I { }",
        "(ExtensionDeclaration extendedType:(NameTerm name:S) bases:(BasesClause "
        "bases:[(NameTerm name:I)]) body:(DeclarationBody))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "extension<T> Array<T> { }",
        "(ExtensionDeclaration genericParameters:(GenericParametersClause "
        "parameters:[(GenericTypeParameter name:T)]) extendedType:(NameTerm name:Array "
        "genericArguments:(GenericArgumentsClause arguments:[(PositionalArgument "
        "value:(NameTerm name:T))])) body:(DeclarationBody))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "typealias A = B<int>;",
        "(TypeAliasDeclaration name:A type:(NameTerm name:B "
        "genericArguments:(GenericArgumentsClause arguments:[(PositionalArgument "
        "value:(NameTerm name:int))])))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "struct S { init(a : int) { } }",
        "(StructDeclaration name:S body:(DeclarationBody "
        "declarations:[(ConstructorDeclaration signature:(FunctionSignature "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration name:a "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int)))])) "
        "body:(BlockStatement))]))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "struct S { subscript(i : int) -> int { get; set; } }",
        "(StructDeclaration name:S body:(DeclarationBody "
        "declarations:[(SubscriptDeclaration signature:(FunctionSignature "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration name:i "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int)))]) "
        "resultType:(ResultTypeClause type:(NameTerm name:int))) body:(AccessorBody "
        "accessors:[(AccessorDeclaration accessorKeyword:get) (AccessorDeclaration "
        "accessorKeyword:set)]))]))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "struct S { property p : int { get { return 1; } set(v : int) { } } }",
        "(StructDeclaration name:S body:(DeclarationBody "
        "declarations:[(PropertyDeclaration name:p typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:int)) body:(AccessorBody accessors:[(AccessorDeclaration "
        "accessorKeyword:get body:(BlockStatement statements:[(ReturnStatement "
        "value:(LiteralTerm literal:1))])) (AccessorDeclaration accessorKeyword:set "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration name:v "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int)))]) "
        "body:(BlockStatement))]))]))");

    // An accessor body holds at least one accessor.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfSourceUnit,
        "struct S { property p : int { } }",
        "20001");

    // The legacy language allows a `;` after the `}` of a type. The language has no
    // empty declaration, so the parser reports that `;`, and keeps the type.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "struct S { };", "20203");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "struct S { };",
        "(StructDeclaration name:S body:(DeclarationBody))");
}

// The test `parserParsesEnumDeclarations` checks the two forms of the body of an
// `enum`, of which the first entry of the body chooses one.
//
SLANG_UNIT_TEST(parserParsesEnumDeclarations, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "enum E { A, B = 1, }",
        "(EnumDeclaration name:E caseListBody:(EnumCaseListBody cases:[(EnumCase name:A) "
        "(EnumCase name:B initialValue:(InitialValueClause value:(LiteralTerm "
        "literal:1)))]))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "enum E { [X] A }",
        "(EnumDeclaration name:E caseListBody:(EnumCaseListBody cases:[(EnumCase "
        "modifiers:[(Attribute name:X)] name:A)]))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "enum E : int { case A; case B = 2; func f(); }",
        "(EnumDeclaration name:E bases:(BasesClause bases:[(NameTerm name:int)]) "
        "declarationBody:(DeclarationBody declarations:[(EnumCaseDeclaration name:A) "
        "(EnumCaseDeclaration name:B initialValue:(InitialValueClause value:(LiteralTerm "
        "literal:2))) (FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)))]))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "enum E { }",
        "(EnumDeclaration name:E declarationBody:(DeclarationBody))");

    // The first entry of the body chooses the form, and the parser reports an entry
    // of the other form. An entry that has neither form is an unexpected token.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "enum E { A, case B; }", "20215");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "enum E { A, case B, C }",
        "(EnumDeclaration name:E caseListBody:(EnumCaseListBody cases:[(EnumCase name:A) "
        "(EnumCase name:<missing>) (EnumCase name:C)]))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "enum E { case A; B }", "20215");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "enum E { case A; + }", "20001");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "struct S { A, B }", "20001");
}

// The test `parserParsesGenericParameters` checks the three forms of generic
// parameter, and that an identifier that a generic parameter binds is a name even when
// it spells a keyword.
//
SLANG_UNIT_TEST(parserParsesGenericParameters, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func f<T, U : I, V = int, let N : int, each P>();",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "genericParameters:(GenericParametersClause parameters:[(GenericTypeParameter "
        "name:T) (GenericTypeParameter name:U typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:I))) (GenericTypeParameter name:V "
        "defaultValue:(DefaultValueClause value:(NameTerm name:int))) "
        "(GenericValueParameter name:N typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:int))) (GenericPackParameter name:P)]) "
        "parameters:(ParametersClause)))");

    // An identifier before a `,`, a `:` or the `>` is the name of a type parameter,
    // whatever it spells.
    //
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func f<let, each : I>();",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "genericParameters:(GenericParametersClause parameters:[(GenericTypeParameter "
        "name:let) (GenericTypeParameter name:each typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:I)))]) parameters:(ParametersClause)))");

    // The `<` of a generic parameters clause touches the token before it. The clause
    // of a function whose name is an operator is the exception.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "struct S<T> { }", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "struct S <T> { }", "20205");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "extension <T> S { }", "20205");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "func + <T>(a : T);", "");

    // A generic parameters clause has at least one parameter.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "func f<>();", "20001");
}

// The test `parserParsesWhereClauses` checks the two forms of proposition.
//
SLANG_UNIT_TEST(parserParsesWhereClauses, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func f<T>() where T : I where T.A == int;",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "genericParameters:(GenericParametersClause parameters:[(GenericTypeParameter "
        "name:T)]) parameters:(ParametersClause) requirements:[(WhereClause "
        "proposition:(ConformanceProposition subject:(NameTerm name:T) type:(NameTerm "
        "name:I))) (WhereClause proposition:(ExpressionProposition expression:(InfixTerm "
        "left:(MemberTerm base:(NameTerm name:T) name:A) operatorToken:== "
        "right:(NameTerm name:int))))]))");
}

//
// # Terms
//

// The test `parserParsesPrimaryTerms` checks the terms that have no operand.
//
SLANG_UNIT_TEST(parserParsesPrimaryTerms, NoRenderApi)
{
    SLANG_CHECK_RENDERING(renderTerm, "1", "(LiteralTerm literal:1)");
    SLANG_CHECK_RENDERING(renderTerm, "1.5", "(LiteralTerm literal:1.5)");
    SLANG_CHECK_RENDERING(renderTerm, "\"s\"", "(LiteralTerm literal:\"s\")");
    SLANG_CHECK_RENDERING(renderTerm, "'c'", "(LiteralTerm literal:'c')");
    SLANG_CHECK_RENDERING(renderTerm, "x", "(NameTerm name:x)");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "x<int>",
        "(NameTerm name:x genericArguments:(GenericArgumentsClause "
        "arguments:[(PositionalArgument value:(NameTerm name:int))]))");
    SLANG_CHECK_RENDERING(renderTerm, "this", "(KeywordTerm keyword:this)");
    SLANG_CHECK_RENDERING(renderTerm, "none", "(KeywordTerm keyword:none)");

    // The lexer takes a `<` that touches the token after it for an opening angle
    // bracket. The grammar also requires that bracket to touch the name before it.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "x <int>(1)", "20205");

    // A `_` is no term, and a token that begins no term leaves an error term.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "_", "20213");
    SLANG_CHECK_RENDERING(renderTerm, "_", "(ErrorTerm)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "", "20001");
    SLANG_CHECK_RENDERING(renderTerm, "", "(ErrorTerm)");
}

// The test `parserParsesParenthesesAndTuples` checks that the number of terms between
// parentheses, and a comma after one term, decide what the parentheses are.
//
SLANG_UNIT_TEST(parserParsesParenthesesAndTuples, NoRenderApi)
{
    SLANG_CHECK_RENDERING(renderTerm, "(x)", "(ParenthesizedTerm term:(NameTerm name:x))");
    SLANG_CHECK_RENDERING(renderTerm, "()", "(TupleTerm)");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "(a, b)",
        "(TupleTerm elements:[(NameTerm name:a) (NameTerm name:b)])");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "(a, b,)",
        "(TupleTerm elements:[(NameTerm name:a) (NameTerm name:b)])");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "(a, b,)", "");
    SLANG_CHECK_RENDERING(renderTerm, "(a,)", "(TupleTerm elements:[(NameTerm name:a)])");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "(a,)", "20208");
}

// The test `parserParsesPostfixTerms` checks member accesses, calls, subscripts and
// postfix operators, each of which applies to the postfix term before it.
//
SLANG_UNIT_TEST(parserParsesPostfixTerms, NoRenderApi)
{
    SLANG_CHECK_RENDERING(renderTerm, "a.b", "(MemberTerm base:(NameTerm name:a) name:b)");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a.b<int>.c",
        "(MemberTerm base:(MemberTerm base:(NameTerm name:a) name:b "
        "genericArguments:(GenericArgumentsClause arguments:[(PositionalArgument "
        "value:(NameTerm name:int))])) name:c)");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "f(a, b)",
        "(CallTerm callee:(NameTerm name:f) arguments:(CallArgumentsClause "
        "arguments:[(PositionalArgument value:(NameTerm name:a)) (PositionalArgument "
        "value:(NameTerm name:b))]))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a[i]",
        "(SubscriptTerm base:(NameTerm name:a) arguments:(SubscriptArgumentsClause "
        "arguments:[(PositionalArgument value:(NameTerm name:i))]))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a++",
        "(PostfixOperatorTerm operand:(NameTerm name:a) operatorToken:++)");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a.b(c)[d]++",
        "(PostfixOperatorTerm operand:(SubscriptTerm base:(CallTerm callee:(MemberTerm "
        "base:(NameTerm name:a) name:b) arguments:(CallArgumentsClause "
        "arguments:[(PositionalArgument value:(NameTerm name:c))])) "
        "arguments:(SubscriptArgumentsClause arguments:[(PositionalArgument "
        "value:(NameTerm name:d))])) operatorToken:++)");

    // An operator token that is a postfix operator, and no infix operator, is a
    // postfix operator after a term, whatever the space around it. The parser reports
    // the token when the lexer gave it another fixity.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "x ++;", "20201");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "x ++;",
        "(ExpressionStatement expression:(PostfixOperatorTerm operand:(NameTerm name:x) "
        "operatorToken:++))");

    // The language reserves a number after a `.`, and a `?` that follows a term and
    // begins no conditional.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "t.0", "20209");
    SLANG_CHECK_RENDERING(renderTerm, "t.0", "(MemberTerm base:(NameTerm name:t) name:<missing>)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "var o : int? = none;", "20210");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "var o : int? = none;",
        "(VariableDeclaration variableKeyword:var name:o "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int)) "
        "initialValue:(InitialValueClause value:(KeywordTerm keyword:none)))");
}

// The test `parserParsesPrefixTerms` checks prefix operators and the keywords that
// stand where a prefix operator can, and that the parser reads the fixity that the
// lexer gave an operator token.
//
SLANG_UNIT_TEST(parserParsesPrefixTerms, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderTerm,
        "-a",
        "(PrefixOperatorTerm operatorToken:- operand:(NameTerm name:a))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "!-a",
        "(PrefixOperatorTerm operatorToken:! operand:(PrefixOperatorTerm operatorToken:- "
        "operand:(NameTerm name:a)))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "-a.b",
        "(PrefixOperatorTerm operatorToken:- operand:(MemberTerm base:(NameTerm name:a) "
        "name:b))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "try f()",
        "(TryTerm operand:(CallTerm callee:(NameTerm name:f) "
        "arguments:(CallArgumentsClause)))");
    SLANG_CHECK_RENDERING(renderTerm, "each T", "(EachTerm operand:(NameTerm name:T))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a - -b",
        "(InfixTerm left:(NameTerm name:a) operatorToken:- right:(PrefixOperatorTerm "
        "operatorToken:- operand:(NameTerm name:b)))");

    // An operator token with space on both sides is infix, and one with space only
    // before it is prefix. The parser reports a token whose fixity does not fit its
    // place, and goes by the place.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "- a", "20201");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "- a",
        "(PrefixOperatorTerm operatorToken:- operand:(NameTerm name:a))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a -b", "20201");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a -b",
        "(InfixTerm left:(NameTerm name:a) operatorToken:- right:(NameTerm name:b))");

    // Where the grammar has no operator with the spelling of a token and a fixity
    // that the place of the token allows, the parser reports the token and skips it.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "^a", "20202");
    SLANG_CHECK_RENDERING(renderTerm, "^a", "(NameTerm name:a)");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a ! b", "20202");
}

// The test `parserGivesInfixOperatorsPrecedence` checks the levels of the infix
// operators, and that the operators of one level associate to the left.
//
SLANG_UNIT_TEST(parserGivesInfixOperatorsPrecedence, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a + b * c",
        "(InfixTerm left:(NameTerm name:a) operatorToken:+ right:(InfixTerm "
        "left:(NameTerm name:b) operatorToken:* right:(NameTerm name:c)))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a * b + c",
        "(InfixTerm left:(InfixTerm left:(NameTerm name:a) operatorToken:* "
        "right:(NameTerm name:b)) operatorToken:+ right:(NameTerm name:c))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a - b - c",
        "(InfixTerm left:(InfixTerm left:(NameTerm name:a) operatorToken:- "
        "right:(NameTerm name:b)) operatorToken:- right:(NameTerm name:c))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a || b && c",
        "(InfixTerm left:(NameTerm name:a) operatorToken:|| right:(InfixTerm "
        "left:(NameTerm name:b) operatorToken:&& right:(NameTerm name:c)))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a == b && c < d",
        "(InfixTerm left:(InfixTerm left:(NameTerm name:a) operatorToken:== "
        "right:(NameTerm name:b)) operatorToken:&& right:(InfixTerm left:(NameTerm "
        "name:c) operatorToken:< right:(NameTerm name:d)))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a + b << c",
        "(InfixTerm left:(InfixTerm left:(NameTerm name:a) operatorToken:+ "
        "right:(NameTerm name:b)) operatorToken:<< right:(NameTerm name:c))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a * (b + c)",
        "(InfixTerm left:(NameTerm name:a) operatorToken:* right:(ParenthesizedTerm "
        "term:(InfixTerm left:(NameTerm name:b) operatorToken:+ right:(NameTerm "
        "name:c))))");

    // The bitwise operators have three levels of their own, between the logical
    // operators and the comparisons.
    //
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a | b ^ c & d",
        "(InfixTerm left:(NameTerm name:a) operatorToken:| right:(InfixTerm left:(NameTerm "
        "name:b) operatorToken:^ right:(InfixTerm left:(NameTerm name:c) operatorToken:& "
        "right:(NameTerm name:d))))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a && b | c != d > e >> f",
        "(InfixTerm left:(NameTerm name:a) operatorToken:&& right:(InfixTerm left:(NameTerm "
        "name:b) operatorToken:| right:(InfixTerm left:(NameTerm name:c) operatorToken:!= "
        "right:(InfixTerm left:(NameTerm name:d) operatorToken:> right:(InfixTerm "
        "left:(NameTerm name:e) operatorToken:>> right:(NameTerm name:f))))))");
}

// The test `parserReportsMixesThatNeedParentheses` checks the relation that says which
// two infix operators cannot stand together without parentheses. The relation is
// ordered: `a & b * c` needs parentheses, and `a * b & c` does not.
//
SLANG_UNIT_TEST(parserReportsMixesThatNeedParentheses, NoRenderApi)
{
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a + b * c", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a - b - c", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a || b && c", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a == b && c < d", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a + b << c", "20200");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a << b + c", "20200");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a << b << c", "20200");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a < b < c", "20200");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a < b == c", "20200");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a & b == c", "20200");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a & b * c", "20200");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a * b & c", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a | b ^ c", "20200");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a ^ b | c", "");

    // Parentheses around an operand take it out of the rule.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "(a & b) == c", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a << (b << c)", "");

    // The parser checks each infix operator against the infix operator of each of its
    // operands, so one term can have several reports.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a < b < c < d", "20200 20200");
}

// The test `parserParsesConditionalsAndCompoundAssignments` checks the two levels below
// the infix operators, both of which associate to the right.
//
SLANG_UNIT_TEST(parserParsesConditionalsAndCompoundAssignments, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a ? b : c",
        "(ConditionalTerm condition:(NameTerm name:a) thenTerm:(NameTerm name:b) "
        "elseTerm:(NameTerm name:c))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a ? b : c ? d : e",
        "(ConditionalTerm condition:(NameTerm name:a) thenTerm:(NameTerm name:b) "
        "elseTerm:(ConditionalTerm condition:(NameTerm name:c) thenTerm:(NameTerm "
        "name:d) elseTerm:(NameTerm name:e)))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a || b ? c : d",
        "(ConditionalTerm condition:(InfixTerm left:(NameTerm name:a) operatorToken:|| "
        "right:(NameTerm name:b)) thenTerm:(NameTerm name:c) elseTerm:(NameTerm name:d))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a += b",
        "(InfixTerm left:(NameTerm name:a) operatorToken:+= right:(NameTerm name:b))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a += b -= c",
        "(InfixTerm left:(NameTerm name:a) operatorToken:+= right:(InfixTerm "
        "left:(NameTerm name:b) operatorToken:-= right:(NameTerm name:c)))");

    // A compound assignment operator is an infix operator that binds less tightly than
    // every other, and it takes a whole term on its right.
    //
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a += b + c",
        "(InfixTerm left:(NameTerm name:a) operatorToken:+= right:(InfixTerm "
        "left:(NameTerm name:b) operatorToken:+ right:(NameTerm name:c)))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a + b += c",
        "(InfixTerm left:(InfixTerm left:(NameTerm name:a) operatorToken:+ "
        "right:(NameTerm name:b)) operatorToken:+= right:(NameTerm name:c))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a & b += c == d", "");

    // The productions group `a ? b : c += d` as `(a ? b : c) += d`, and C++ groups it
    // as `a ? b : (c += d)`, so the conditional needs parentheses.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a ? b : c += d", "20217");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "(a ? b : c) += d", "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfTerm, "a ? b : (c += d)", "");
}

// The test `parserParsesLambdasAndFunctionTypes` checks lambda terms and function type
// terms, which the token after a pair of parentheses, or after a term, selects.
//
SLANG_UNIT_TEST(parserParsesLambdasAndFunctionTypes, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderTerm,
        "(a, b : int) => a + b",
        "(LambdaTerm parameters:(LambdaParametersClause parameters:[(LambdaParameter "
        "name:a) (LambdaParameter name:b typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:int)))]) expressionBody:(InfixTerm left:(NameTerm name:a) "
        "operatorToken:+ right:(NameTerm name:b)))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "() => { return 1; }",
        "(LambdaTerm parameters:(LambdaParametersClause) blockBody:(BlockStatement "
        "statements:[(ReturnStatement value:(LiteralTerm literal:1))]))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "(int, float) -> bool",
        "(FunctionTypeTerm parameterTypes:(ParameterTypesClause types:[(NameTerm "
        "name:int) (NameTerm name:float)]) resultType:(NameTerm name:bool))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "int -> float -> bool",
        "(FunctionTypeTerm parameterType:(NameTerm name:int) "
        "resultType:(FunctionTypeTerm parameterType:(NameTerm name:float) "
        "resultType:(NameTerm name:bool)))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "(int) throws E -> float",
        "(FunctionTypeTerm parameterTypes:(ParameterTypesClause types:[(NameTerm "
        "name:int)]) effects:[(ThrowsClause errorType:(NameTerm name:E))] "
        "resultType:(NameTerm name:float))");
}

// The test `parserParsesKeywordTerms` checks the terms that begin with a keyword and
// take a whole term after it: a term with a passing mode, and the `throw` and `expand`
// terms.
//
SLANG_UNIT_TEST(parserParsesKeywordTerms, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderTerm,
        "inout int",
        "(PassingModeTerm passingMode:inout type:(NameTerm name:int))");
    SLANG_CHECK_RENDERING(renderTerm, "throw e", "(ThrowTerm operand:(NameTerm name:e))");
    SLANG_CHECK_RENDERING(
        renderTerm,
        "expand f(each x)",
        "(ExpandTerm operand:(CallTerm callee:(NameTerm name:f) "
        "arguments:(CallArgumentsClause arguments:[(PositionalArgument value:(EachTerm "
        "operand:(NameTerm name:x)))])))");
}

//
// # Statements
//

// The test `parserParsesBlocksAndBindings` checks blocks, binding statements, and the
// forms of binding pattern.
//
SLANG_UNIT_TEST(parserParsesBlocksAndBindings, NoRenderApi)
{
    SLANG_CHECK_RENDERING(renderStatements, "", "");
    SLANG_CHECK_RENDERING(renderStatements, "{ }", "(BlockStatement)");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "{ { } f(); }",
        "(BlockStatement statements:[(BlockStatement) (ExpressionStatement "
        "expression:(CallTerm callee:(NameTerm name:f) "
        "arguments:(CallArgumentsClause)))])");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "let x = 1;",
        "(BindingStatement binding:(Binding variableKeyword:let "
        "pattern:(NameBindingPattern name:x) initialValue:(InitialValueClause "
        "value:(LiteralTerm literal:1))))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "var (a, b : int) = t;",
        "(BindingStatement binding:(Binding variableKeyword:var "
        "pattern:(TupleBindingPattern elements:[(NameBindingPattern name:a) "
        "(NameBindingPattern name:b typeAscription:(TypeAscriptionClause type:(NameTerm "
        "name:int)))]) initialValue:(InitialValueClause value:(NameTerm name:t))))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "let _ = f();",
        "(BindingStatement binding:(Binding variableKeyword:let "
        "pattern:(NameBindingPattern name:_) initialValue:(InitialValueClause "
        "value:(CallTerm callee:(NameTerm name:f) arguments:(CallArgumentsClause)))))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "static let x = 1;",
        "(BindingStatement modifiers:[(StaticModifier)] binding:(Binding "
        "variableKeyword:let pattern:(NameBindingPattern name:x) "
        "initialValue:(InitialValueClause value:(LiteralTerm literal:1))))");

    // A tuple pattern has two or more elements.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "let (p) = e;", "20218");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "let () = e;", "20001");

    // A `;` ends no statement by itself, and the only declaration among statements is
    // a binding.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, ";", "20204");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "; f();",
        "(ErrorStatement) (ExpressionStatement expression:(CallTerm callee:(NameTerm "
        "name:f) arguments:(CallArgumentsClause)))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "func g() { }", "30102");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "struct S { var a : int; }", "30102");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "func g() { } f();",
        "(ErrorStatement) (ExpressionStatement expression:(CallTerm callee:(NameTerm "
        "name:f) arguments:(CallArgumentsClause)))");
}

// The test `parserParsesAssignmentsAndExpressionStatements` checks the statements that
// begin with a term.
//
SLANG_UNIT_TEST(parserParsesAssignmentsAndExpressionStatements, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderStatements,
        "a = b;",
        "(AssignmentStatement assignment:(Assignment target:(NameTerm name:a) "
        "value:(NameTerm name:b)))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "a.b[c] = d + e;",
        "(AssignmentStatement assignment:(Assignment target:(SubscriptTerm "
        "base:(MemberTerm base:(NameTerm name:a) name:b) "
        "arguments:(SubscriptArgumentsClause arguments:[(PositionalArgument "
        "value:(NameTerm name:c))])) value:(InfixTerm left:(NameTerm name:d) "
        "operatorToken:+ right:(NameTerm name:e))))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "f(x);",
        "(ExpressionStatement expression:(CallTerm callee:(NameTerm name:f) "
        "arguments:(CallArgumentsClause arguments:[(PositionalArgument value:(NameTerm "
        "name:x))])))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "a += 1;",
        "(ExpressionStatement expression:(InfixTerm left:(NameTerm name:a) "
        "operatorToken:+= right:(LiteralTerm literal:1)))");

    // An assignment is a statement, and no part of an expression.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "a = b = c;", "20207");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "if (a = b) { }", "20207");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "f(a = b);", "20207");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "let x : int = 1 = 2;", "20207");

    // A conditional before the `=` needs parentheses, as before a compound assignment.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "a ? b : c = d;", "20217");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "(a ? b : c) = d;", "");
}

// The test `parserParsesConditionalStatements` checks `if` and `switch` statements, and
// the conditions and patterns that they hold.
//
SLANG_UNIT_TEST(parserParsesConditionalStatements, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderStatements,
        "if (a) b; else c;",
        "(IfStatement condition:(ConditionClause condition:(ExpressionCondition "
        "expression:(NameTerm name:a))) body:(ExpressionStatement expression:(NameTerm "
        "name:b)) elseClause:(ElseClause body:(ExpressionStatement expression:(NameTerm "
        "name:c))))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "if (let x = f()) { } else if (c) { }",
        "(IfStatement condition:(ConditionClause condition:(OptionalBindingCondition "
        "binding:(Binding variableKeyword:let pattern:(NameBindingPattern name:x) "
        "initialValue:(InitialValueClause value:(CallTerm callee:(NameTerm name:f) "
        "arguments:(CallArgumentsClause)))))) body:(BlockStatement) "
        "elseClause:(ElseClause body:(IfStatement condition:(ConditionClause "
        "condition:(ExpressionCondition expression:(NameTerm name:c))) "
        "body:(BlockStatement))))");

    // An `else` belongs to the nearest `if`.
    //
    SLANG_CHECK_RENDERING(
        renderStatements,
        "if (a) if (b) c; else d;",
        "(IfStatement condition:(ConditionClause condition:(ExpressionCondition "
        "expression:(NameTerm name:a))) body:(IfStatement condition:(ConditionClause "
        "condition:(ExpressionCondition expression:(NameTerm name:b))) "
        "body:(ExpressionStatement expression:(NameTerm name:c)) elseClause:(ElseClause "
        "body:(ExpressionStatement expression:(NameTerm name:d)))))");

    SLANG_CHECK_RENDERING(
        renderStatements,
        "switch (x) { case 1: case 2: f(); break; case _: default: g(); }",
        "(SwitchStatement subject:(NameTerm name:x) cases:[(SwitchCase "
        "labels:[(CaseLabel pattern:(ExpressionMatchingPattern expression:(LiteralTerm "
        "literal:1))) (CaseLabel pattern:(ExpressionMatchingPattern "
        "expression:(LiteralTerm literal:2)))] statements:[(ExpressionStatement "
        "expression:(CallTerm callee:(NameTerm name:f) arguments:(CallArgumentsClause))) "
        "(BreakStatement)]) (SwitchCase labels:[(CaseLabel "
        "pattern:(WildcardMatchingPattern)) (DefaultLabel)] "
        "statements:[(ExpressionStatement expression:(CallTerm callee:(NameTerm name:g) "
        "arguments:(CallArgumentsClause)))])])");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "switch (x) { }",
        "(SwitchStatement subject:(NameTerm name:x))");

    // A label of a `switch` stands directly in the body of one, and the body begins
    // with a label.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "case 1: f();", "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfStatements,
        "switch (x) { case 1: { default: f(); } }",
        "39999");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "case 1: f();",
        "(SwitchLabelStatement label:(CaseLabel pattern:(ExpressionMatchingPattern "
        "expression:(LiteralTerm literal:1)))) (ExpressionStatement expression:(CallTerm "
        "callee:(NameTerm name:f) arguments:(CallArgumentsClause)))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfStatements,
        "switch (x) { f(); case 1: g(); }",
        "20001");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "switch (x) { f(); case 1: g(); }",
        "(SwitchStatement subject:(NameTerm name:x) cases:[(SwitchCase "
        "statements:[(ExpressionStatement expression:(CallTerm callee:(NameTerm name:f) "
        "arguments:(CallArgumentsClause)))]) (SwitchCase labels:[(CaseLabel "
        "pattern:(ExpressionMatchingPattern expression:(LiteralTerm literal:1)))] "
        "statements:[(ExpressionStatement expression:(CallTerm callee:(NameTerm name:g) "
        "arguments:(CallArgumentsClause)))])])");

    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "if a { }", "20001");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "if (c)",
        "(IfStatement condition:(ConditionClause condition:(ExpressionCondition "
        "expression:(NameTerm name:c))) body:(ErrorStatement))");
}

// The test `parserParsesLoops` checks the loop statements, and that a `;` directly
// inside the parentheses of a `for` statement selects its C-style form.
//
SLANG_UNIT_TEST(parserParsesLoops, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderStatements,
        "for (var i = 0; i < n; i++) f(i);",
        "(CStyleForStatement initializer:(BindingForInitializer binding:(Binding "
        "variableKeyword:var pattern:(NameBindingPattern name:i) "
        "initialValue:(InitialValueClause value:(LiteralTerm literal:0)))) "
        "condition:(InfixTerm left:(NameTerm name:i) operatorToken:< right:(NameTerm "
        "name:n)) step:(ExpressionForAction expression:(PostfixOperatorTerm "
        "operand:(NameTerm name:i) operatorToken:++)) body:(ExpressionStatement "
        "expression:(CallTerm callee:(NameTerm name:f) arguments:(CallArgumentsClause "
        "arguments:[(PositionalArgument value:(NameTerm name:i))]))))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "for (;;) { }",
        "(CStyleForStatement body:(BlockStatement))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "for (i = 0; ; i = i + 1) { }",
        "(CStyleForStatement initializer:(AssignmentForAction assignment:(Assignment "
        "target:(NameTerm name:i) value:(LiteralTerm literal:0))) "
        "step:(AssignmentForAction assignment:(Assignment target:(NameTerm name:i) "
        "value:(InfixTerm left:(NameTerm name:i) operatorToken:+ right:(LiteralTerm "
        "literal:1)))) body:(BlockStatement))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "for (x in xs) f(x);",
        "(ForInStatement pattern:(NameBindingPattern name:x) inClause:(InClause "
        "sequence:(NameTerm name:xs)) body:(ExpressionStatement expression:(CallTerm "
        "callee:(NameTerm name:f) arguments:(CallArgumentsClause "
        "arguments:[(PositionalArgument value:(NameTerm name:x))]))))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "for ((a, b) in pairs) { }",
        "(ForInStatement pattern:(TupleBindingPattern elements:[(NameBindingPattern "
        "name:a) (NameBindingPattern name:b)]) inClause:(InClause sequence:(NameTerm "
        "name:pairs)) body:(BlockStatement))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "for (x in f(() => { g(); })) { }",
        "(ForInStatement pattern:(NameBindingPattern name:x) inClause:(InClause "
        "sequence:(CallTerm callee:(NameTerm name:f) arguments:(CallArgumentsClause "
        "arguments:[(PositionalArgument value:(LambdaTerm "
        "parameters:(LambdaParametersClause) blockBody:(BlockStatement "
        "statements:[(ExpressionStatement expression:(CallTerm callee:(NameTerm name:g) "
        "arguments:(CallArgumentsClause)))])))]))) body:(BlockStatement))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "while (c) { }",
        "(WhileStatement condition:(ConditionClause condition:(ExpressionCondition "
        "expression:(NameTerm name:c))) body:(BlockStatement))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "while (let x = next()) { }",
        "(WhileStatement condition:(ConditionClause condition:(OptionalBindingCondition "
        "binding:(Binding variableKeyword:let pattern:(NameBindingPattern name:x) "
        "initialValue:(InitialValueClause value:(CallTerm callee:(NameTerm name:next) "
        "arguments:(CallArgumentsClause)))))) body:(BlockStatement))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "do { } while (c);",
        "(DoWhileStatement body:(BlockStatement) whileClause:(DoWhileClause "
        "condition:(NameTerm name:c)))");

    // The variable of a `for`-`in` loop is declared by its name alone. An identifier
    // that a construct binds is a name even when it spells a keyword, so the `let` of
    // `let in xs` is the variable.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "for (let x in xs) { }", "20028");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "for (let x in xs) { }",
        "(ForInStatement pattern:(NameBindingPattern name:x) inClause:(InClause "
        "sequence:(NameTerm name:xs)) body:(BlockStatement))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "for (let in xs) { }", "");

    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "do { }", "20001");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "do { }",
        "(DoWhileStatement body:(BlockStatement) whileClause:(DoWhileClause missing))");
}

// The test `parserParsesDoCatchStatements` checks a `do` statement with `catch` clauses,
// with and without a parameter.
//
SLANG_UNIT_TEST(parserParsesDoCatchStatements, NoRenderApi)
{
    SLANG_CHECK_RENDERING(
        renderStatements,
        "do f(); catch (e : E) { } catch { }",
        "(DoCatchStatement body:(ExpressionStatement expression:(CallTerm "
        "callee:(NameTerm name:f) arguments:(CallArgumentsClause))) "
        "catchClauses:[(CatchClause parameters:(ParametersClause "
        "parameters:[(ParameterDeclaration name:e typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:E)))]) body:(BlockStatement)) (CatchClause "
        "body:(BlockStatement))])");
}

// The test `parserParsesJumpsAndLabels` checks the statements that transfer control,
// `defer` statements, and labeled statements.
//
SLANG_UNIT_TEST(parserParsesJumpsAndLabels, NoRenderApi)
{
    SLANG_CHECK_RENDERING(renderStatements, "return;", "(ReturnStatement)");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "return x + 1;",
        "(ReturnStatement value:(InfixTerm left:(NameTerm name:x) operatorToken:+ "
        "right:(LiteralTerm literal:1)))");
    SLANG_CHECK_RENDERING(renderStatements, "break;", "(BreakStatement)");
    SLANG_CHECK_RENDERING(renderStatements, "break outer;", "(BreakStatement label:outer)");
    SLANG_CHECK_RENDERING(renderStatements, "continue;", "(ContinueStatement)");
    SLANG_CHECK_RENDERING(renderStatements, "discard;", "(DiscardStatement)");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "defer f();",
        "(DeferStatement body:(ExpressionStatement expression:(CallTerm callee:(NameTerm "
        "name:f) arguments:(CallArgumentsClause))))");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "outer: while (c) { }",
        "(LabeledStatement label:outer statement:(WhileStatement "
        "condition:(ConditionClause condition:(ExpressionCondition expression:(NameTerm "
        "name:c))) body:(BlockStatement)))");
}

//
// # Keywords
//

// The test `parserTakesDeclaredNameOverKeyword` checks that the language has no
// reserved words: where the grammar allows a name, an identifier that the source text
// declares in a scope around it is that name, whatever syntax its spelling has
// elsewhere.
//
SLANG_UNIT_TEST(parserTakesDeclaredNameOverKeyword, NoRenderApi)
{
    // A parameter hides a keyword in the body of its function, and not in the body of
    // another function.
    //
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func f(default : int) { default = 1; }",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration name:default "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int)))])) "
        "body:(BlockStatement statements:[(AssignmentStatement assignment:(Assignment "
        "target:(NameTerm name:default) value:(LiteralTerm literal:1)))]))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfSourceUnit,
        "func f(default : int) { default = 1; }",
        "");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "func f() { default: g(); }", "39999");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfSourceUnit,
        "func f(default : int) { } func g() { default: h(); }",
        "39999");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "g(in x);",
        "(ExpressionStatement expression:(CallTerm callee:(NameTerm name:g) "
        "arguments:(CallArgumentsClause arguments:[(PositionalArgument "
        "value:(PassingModeTerm passingMode:in type:(NameTerm name:x)))])))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func f(in : int) -> int { return in; }",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration name:in "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int)))]) "
        "resultType:(ResultTypeClause type:(NameTerm name:int))) body:(BlockStatement "
        "statements:[(ReturnStatement value:(NameTerm name:in))]))");

    // A declaration at module scope hides a keyword in the whole module, before the
    // declaration as well as after it, and a member of a type hides one in the body of
    // the type.
    //
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func f() { return this; }",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)) body:(BlockStatement "
        "statements:[(ReturnStatement value:(KeywordTerm keyword:this))]))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func f() { return this; } let this = 1;",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)) body:(BlockStatement "
        "statements:[(ReturnStatement value:(NameTerm name:this))])) "
        "(VariableDeclaration variableKeyword:let name:this "
        "initialValue:(InitialValueClause value:(LiteralTerm literal:1)))");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "struct S { func f() { if = 1; } var if : int; }",
        "(StructDeclaration name:S body:(DeclarationBody "
        "declarations:[(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)) body:(BlockStatement "
        "statements:[(AssignmentStatement assignment:(Assignment target:(NameTerm "
        "name:if) value:(LiteralTerm literal:1)))])) (VariableDeclaration "
        "variableKeyword:var name:if typeAscription:(TypeAscriptionClause type:(NameTerm "
        "name:int)))]))");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfSourceUnit,
        "struct S { func f() { if = 1; } var if : int; }",
        "");

    // A binding hides a keyword from the end of its statement to the end of its block.
    //
    SLANG_CHECK_RENDERING(
        renderStatements,
        "{ let if = 1; if = 2; } if (c) { }",
        "(BlockStatement statements:[(BindingStatement binding:(Binding "
        "variableKeyword:let pattern:(NameBindingPattern name:if) "
        "initialValue:(InitialValueClause value:(LiteralTerm literal:1)))) "
        "(AssignmentStatement assignment:(Assignment target:(NameTerm name:if) "
        "value:(LiteralTerm literal:2)))]) (IfStatement condition:(ConditionClause "
        "condition:(ExpressionCondition expression:(NameTerm name:c))) "
        "body:(BlockStatement))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "{ let if = 1; if = 2; } if (c) { }", "");

    // Where the grammar allows only a name, as after a `.` or before the `:` of a
    // parameter, an identifier is a name without any lookup.
    //
    SLANG_CHECK_RENDERING(
        renderTerm,
        "a.if.else",
        "(MemberTerm base:(MemberTerm base:(NameTerm name:a) name:if) name:else)");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "func f(if else : int);",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration externalLabel:if "
        "name:else typeAscription:(TypeAscriptionClause type:(NameTerm name:int)))])))");

    // The parser records each decision that it makes at a mixed position about an
    // identifier that spells a keyword, whichever way it decides, because a name that
    // the module imports could make the decision ambiguous.
    //
    SLANG_CHECK_RENDERING(
        renderMixedPositionUses,
        "func f(default : int) { default = 1; return this; }",
        "default:name return:keyword this:keyword");
}

// The test `parserSharesModuleScopeBetweenSourceUnits` checks that a name that one
// source unit of a module declares at module scope hides a keyword in the others.
//
SLANG_UNIT_TEST(parserSharesModuleScopeBetweenSourceUnits, NoRenderApi)
{
    const UnownedStringSlice texts[] = {
        UnownedStringSlice::fromLiteral("func f() { return this; }"),
        UnownedStringSlice::fromLiteral("let this = 1;"),
    };
    const ParsedModule parsed(makeConstArrayView(texts));
    SLANG_CHECK(parsed.findProblem().getLength() == 0);
    SLANG_CHECK(parsed.sourceUnits.getCount() == 2);

    const SyntaxTree& tree = parsed.sourceUnits[0].tree;
    checkEqual(
        renderNodes(tree, tree.root->declarations.asNodes()),
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)) body:(BlockStatement "
        "statements:[(ReturnStatement value:(NameTerm name:this))]))",
        "the first source unit",
        __FILE__,
        __LINE__);
}

// The test `parserGivesEachBindingConstructItsScope` checks, for each construct that
// binds a name other than those of `parserTakesDeclaredNameOverKeyword`, where the name
// hides a keyword. Each check binds `this`, and the record of the mixed-position uses
// shows whether a later `this` is the name or the keyword.
//
SLANG_UNIT_TEST(parserGivesEachBindingConstructItsScope, NoRenderApi)
{
    // A generic parameter and a parameter of a subscript are visible in the body of
    // their declaration, and a parameter of an accessor in the body of the accessor.
    //
    SLANG_CHECK_RENDERING(
        renderMixedPositionUses,
        "func f<this>() { return this; }",
        "return:keyword this:name");
    SLANG_CHECK_RENDERING(
        renderMixedPositionUses,
        "struct S { subscript(this : int) -> int { get { return this; } } }",
        "return:keyword this:name");
    SLANG_CHECK_RENDERING(
        renderMixedPositionUses,
        "struct S { property p : int { set(this : int) { return this; } get { return this; } } }",
        "return:keyword this:name return:keyword this:keyword");

    // A parameter of a lambda is visible in the body of the lambda, and a parameter of
    // a `catch` clause in the body of the clause.
    //
    SLANG_CHECK_RENDERING(
        renderMixedPositionUses,
        "let g = (this) => this + this;",
        "this:name this:name");
    SLANG_CHECK_RENDERING(
        renderMixedPositionUses,
        "func f() { do { return this; } catch (this : E) { return this; } }",
        "do:keyword return:keyword this:keyword return:keyword this:name");

    // A name that the condition of an `if` binds is visible in the body of the `if`,
    // and not in its `else` clause. A name that the condition of a `while` binds is
    // visible in the body of the loop.
    //
    SLANG_CHECK_RENDERING(
        renderMixedPositionUses,
        "func f() { if (let this = g()) { return this; } else { return this; } }",
        "if:keyword let:keyword return:keyword this:name return:keyword this:keyword");
    SLANG_CHECK_RENDERING(
        renderMixedPositionUses,
        "func f() { while (let this = g()) { return this; } return this; }",
        "while:keyword let:keyword return:keyword this:name return:keyword this:keyword");

    // The variable of either form of `for` is visible in the loop, and not after it.
    //
    SLANG_CHECK_RENDERING(
        renderMixedPositionUses,
        "func f() { for (this in xs) { return this; } return this; }",
        "for:keyword return:keyword this:name return:keyword this:keyword");
    SLANG_CHECK_RENDERING(
        renderMixedPositionUses,
        "func f() { for (var this = 0; this < n; this++) { } return this; }",
        "for:keyword var:keyword this:name this:name return:keyword this:keyword");

    // A case of an enum in the list form is visible in the whole body of the enum.
    //
    SLANG_CHECK_RENDERING(renderMixedPositionUses, "enum E { A = this, this }", "this:name");
}

//
// # Limits on Nesting
//

// The test `parserLimitsNesting` checks that the parser reports a construct that is
// nested more deeply than it allows, or a chain of operators that is longer than it
// allows, once, and that a text well inside the two limits has no report. The checks
// do not depend on the exact limits.
//
SLANG_UNIT_TEST(parserLimitsNesting, NoRenderApi)
{
    // The text of a row is `before`, then the nested part, then `after`. The nested
    // part is some number of copies of `repeatedBeforeCore`, then `core`, and then as
    // many copies of `repeatedAfterCore`.
    //
    struct NestedText
    {
        const char* before;
        const char* repeatedBeforeCore;
        const char* core;
        const char* repeatedAfterCore;
        const char* after;
    };

    // The first three rows nest a term in a term, the next two a statement in a
    // statement, and the sixth a declaration in a declaration. In the last two rows,
    // the parser applies each operator to the term before it, in a loop. No function
    // of the parser calls itself there, and the tree grows deeper all the same.
    //
    static const NestedText kNestedTexts[] = {
        {"let x = ", "(", "1", ")", ";"},
        {"let x = ", "try ", "f()", "", ";"},
        {"let x = ", "a ? b : ", "c", "", ";"},
        {"func f() ", "{ ", "", "}", ""},
        {"func f() { ", "if (a) b; else ", "c;", "", " }"},
        {"", "struct S { ", "", "}", ""},
        {"let x = ", "", "1", " + 1", ";"},
        {"let x = ", "", "a", ".b", ";"},
    };

    const Index countInsideLimits = 20;
    const Index countOutsideLimits = 5000;
    for (const NestedText& nestedText : kNestedTexts)
    {
        for (const Index count : {countInsideLimits, countOutsideLimits})
        {
            StringBuilder text;
            text << nestedText.before
                 << nestText(
                        nestedText.repeatedBeforeCore,
                        nestedText.core,
                        nestedText.repeatedAfterCore,
                        count)
                 << nestedText.after;

            StringBuilder what;
            what << "the diagnostic IDs for " << count << " copies of `"
                 << nestedText.repeatedBeforeCore << nestedText.repeatedAfterCore << "`";
            checkEqual(
                getDiagnosticIDsOfSourceUnit(text.getUnownedSlice()),
                count == countInsideLimits ? "" : "20216",
                what.getBuffer(),
                __FILE__,
                __LINE__);
        }
    }
}

//
// # Syntax Errors
//

// The test `parserRecoversFromSyntaxErrors` checks what the parser keeps of a text with
// a syntax error, and that one error of the text gets one diagnostic.
//
SLANG_UNIT_TEST(parserRecoversFromSyntaxErrors, NoRenderApi)
{
    // Tokens that begin no declaration are skipped up to the end of what would be a
    // declaration, and the declarations after them are parsed.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "garbage more; func f();", "20001");
    SLANG_CHECK_RENDERING(
        renderDeclarations,
        "garbage more; func f();",
        "(ErrorDeclaration) (FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)))");
    SLANG_CHECK_RENDERING(renderSkippedRanges, "garbage more; func f();", "garbage more ;");

    // A statement that lacks its `;` ends before the first token of the next line.
    // Where tokens follow what the parser could parse of a statement, on the line where
    // that ends, the parser skips them up to the `;` of the statement.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "let x = 1\nlet y = 2;", "20001");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "let x = 1\nlet y = 2;",
        "(BindingStatement binding:(Binding variableKeyword:let "
        "pattern:(NameBindingPattern name:x) initialValue:(InitialValueClause "
        "value:(LiteralTerm literal:1))) semicolon:<missing>) (BindingStatement "
        "binding:(Binding variableKeyword:let pattern:(NameBindingPattern name:y) "
        "initialValue:(InitialValueClause value:(LiteralTerm literal:2))))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "foo bar baz; x = 1;", "20001");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "foo bar baz; x = 1;",
        "(ExpressionStatement expression:(NameTerm name:foo)) (AssignmentStatement "
        "assignment:(Assignment target:(NameTerm name:x) value:(LiteralTerm literal:1)))");

    // A token that begins no statement is skipped by itself.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, ", f();", "20001");
    SLANG_CHECK_RENDERING(
        renderStatements,
        ", f();",
        "(ErrorStatement) (ExpressionStatement expression:(CallTerm callee:(NameTerm "
        "name:f) arguments:(CallArgumentsClause)))");

    // In a list, the parser skips the tokens between the end of what it could parse
    // of an item and the next separator, and goes on with the item after the separator.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "f(a b, c);", "20001");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "f(a b, c);",
        "(ExpressionStatement expression:(CallTerm callee:(NameTerm name:f) "
        "arguments:(CallArgumentsClause arguments:[(PositionalArgument value:(NameTerm "
        "name:a)) (PositionalArgument value:(NameTerm name:c))])))");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "func f(a : int b) { }", "20001");

    // The parser skips a token that the lexer has reported without a second
    // diagnostic, and reports a `$`, which no production takes.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "f(); ) g();", "10020");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "a = $ 1;", "20214");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "a = $ 1;",
        "(AssignmentStatement assignment:(Assignment target:(NameTerm name:a) "
        "value:(LiteralTerm literal:1)))");

    // The parser looks ahead past a token that the lexer has reported, as when it
    // tells an assignment from an expression statement, and when it collects the names
    // that a scope declares.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "a ) = b;", "10020");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "a ) = b;",
        "(AssignmentStatement assignment:(Assignment target:(NameTerm name:a) "
        "value:(NameTerm name:b)))");
    SLANG_CHECK_RENDERING(
        renderMixedPositionUses,
        "func f() { return this; } let ) this = 1;",
        "return:keyword this:name");

    // A statement that lacks its `;` also ends before the keyword of a clause that
    // can follow the body that the statement is.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "if (c) x = 1 else y = 2;", "20001");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "if (c) x = 1 else y = 2;",
        "(IfStatement condition:(ConditionClause condition:(ExpressionCondition "
        "expression:(NameTerm name:c))) body:(AssignmentStatement assignment:(Assignment "
        "target:(NameTerm name:x) value:(LiteralTerm literal:1)) semicolon:<missing>) "
        "elseClause:(ElseClause body:(AssignmentStatement assignment:(Assignment "
        "target:(NameTerm name:y) value:(LiteralTerm literal:2)))))");

    // An `if` without a condition has a missing condition clause, and its body is
    // still its body.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfStatements, "if { }", "20001");
    SLANG_CHECK_RENDERING(
        renderStatements,
        "if { }",
        "(IfStatement condition:(ConditionClause missing) body:(BlockStatement))");

    // A label of a `switch` that has a modifier or a label of its own is no label of
    // the `switch`, and the parser reports that a statement is expected in its place.
    //
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfStatements,
        "switch (x) { case 0: [a] case 1: f(); }",
        "20001");
    SLANG_CHECK_RENDERING(
        getDiagnosticIDsOfStatements,
        "switch (x) { case 0: again: case 1: f(); }",
        "20001");

    // A pair of brackets holds one attribute. The parser reports a comma after the
    // attribute as an attempt to write several, and any other token as unexpected.
    //
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "[a, b] func f();", "20212");
    SLANG_CHECK_RENDERING(getDiagnosticIDsOfSourceUnit, "[a b] func f();", "20003");
}

// The test `parserEndsNodeBeforeRejectedTokens` checks that a token that the lexer has
// reported, and that follows the last token of a node, is no token of the node, and
// does not make the node one that contains an error. The exception is a node that
// holds a node without tokens after that token.
//
SLANG_UNIT_TEST(parserEndsNodeBeforeRejectedTokens, NoRenderApi)
{
    // The tokens are `let` `x` `=` `1` `;` `)` `let` and so on, and the lexer reports
    // the `)`, which closes nothing.
    //
    const ParsedModule parsed(UnownedStringSlice::fromLiteral("let x = 1; ) let y = 2;"));
    checkEqual(parsed.findProblem(), "", "the problem of the tree", __FILE__, __LINE__);
    checkEqual(getDiagnosticIDs(parsed.sink), "10020", "the diagnostic IDs", __FILE__, __LINE__);

    const SyntaxTree& tree = parsed.getTree();
    SLANG_CHECK(tree.root->declarations.getCount() == 2);
    const CSTNode* first = tree.root->declarations[0];
    SLANG_CHECK(first->firstToken == 0);
    SLANG_CHECK(first->lastToken == 4);
    SLANG_CHECK(!first->hasFlag(CSTNodeFlag::ContainsError));
    SLANG_CHECK(tree.root->hasFlag(CSTNodeFlag::ContainsError));

    // The tokens are `struct` `S` `)` and `x`. The body that the struct lacks is a
    // missing node, which stands before the `x`, and so after the `)`. The struct
    // holds the place where that node stands, so the `)` is one of its tokens.
    //
    const ParsedModule parsedWithMissingNode(UnownedStringSlice::fromLiteral("struct S ) x"));
    checkEqual(
        parsedWithMissingNode.findProblem(),
        "",
        "the problem of the tree with a missing node",
        __FILE__,
        __LINE__);
    const CSTNode* structDeclaration = parsedWithMissingNode.getTree().root->declarations[0];
    SLANG_CHECK(structDeclaration->firstToken == 0);
    SLANG_CHECK(structDeclaration->lastToken == 2);
    SLANG_CHECK(structDeclaration->hasFlag(CSTNodeFlag::ContainsError));
}
