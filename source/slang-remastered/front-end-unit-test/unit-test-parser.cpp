// unit-test-parser.cpp

//
// This file tests the parser of the remastered front end, through `parseSourceUnit` and
// `parseModule`, which `slang-remastered-parser.h` declares.
//
// Most checks parse a text and compare the dump of a part of its syntax tree, or its
// diagnostics, with a string that the check states. `slang-remastered-cst-dump.h`
// describes the dump. A function of the first part of this file renders one aspect of
// what the parser makes of a text as such a string, and the comment on the function
// gives its form. Each of those functions also asks `ParsedModule::findProblem` of
// `unit-test-support.h` whether the tree is sound, and returns the problem in place of
// what was asked for, so every check of this file is also a check that the tree covers
// its token list.
//
// The tests of the second part are grouped under headings that follow the chapter on
// syntactic structure of the specification, `spec/specification/parsing.md`, whose
// rules they check.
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
// | 20205 | Space before the `<` of a generic list                   |
// | 20206 | Space after the `@` of a rate modifier                   |
// | 20207 | Assignment where an expression is expected               |
// | 20208 | Tuple of one element                                     |
// | 20209 | Member named by a number                                 |
// | 20210 | Postfix `?`                                              |
// | 20211 | Misplaced declaration of the head of a source unit       |
// | 20212 | More than one attribute in a pair of brackets            |
// | 20213 | `_` where a term is expected                             |
// | 20214 | `$` or `$$`                                              |
// | 20215 | Mixed forms of enum case                                 |
// | 20217 | Conditional that needs parentheses                       |
// | 30102 | Declaration where none is allowed                        |
// | 39999 | `case` or `default` outside the body of a `switch`       |
//

#include "slang-remastered/front-end-unit-test/unit-test-support.h"
#include "slang-remastered/front-end/cst/slang-remastered-cst-dump.h"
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

/// Render the declarations of the source unit whose text is `text`, as `renderNodes`
/// renders nodes.
///
String renderDeclarations(UnownedStringSlice text)
{
    const ParsedModule parsed(text);
    const String problem = parsed.findProblem();
    if (problem.getLength() > 0)
        return problem;
    const SyntaxTree& tree = parsed.getTree();
    return renderNodes(tree, tree.root->declarations.asNodes());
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
    const String wrappedText = wrapStatementsInFunction(text);
    const ParsedModule parsed(wrappedText.getUnownedSlice());
    const String problem = parsed.findProblem();
    if (problem.getLength() > 0)
        return problem;

    // An error in `text` can keep the parser from making one function with a body of
    // the wrapped text, and a check that expects statements then fails on this string.
    //
    const SyntaxTree& tree = parsed.getTree();
    if (tree.root->declarations.getCount() != 1)
        return "NOT ONE DECLARATION";
    const CSTFunctionDeclaration* function = as<CSTFunctionDeclaration>(tree.root->declarations[0]);
    if (function == nullptr || function->body == nullptr)
        return "NOT A FUNCTION WITH A BODY";
    return renderNodes(tree, function->body->statements.asNodes());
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
    const String wrappedText = wrapTermInVariable(text);
    const ParsedModule parsed(wrappedText.getUnownedSlice());
    const String problem = parsed.findProblem();
    if (problem.getLength() > 0)
        return problem;

    // As in `renderStatements`, an error in `text` can change what the wrapped text is.
    //
    const SyntaxTree& tree = parsed.getTree();
    if (tree.root->declarations.getCount() != 1)
        return "NOT ONE DECLARATION";
    const CSTVariableDeclaration* variable = as<CSTVariableDeclaration>(tree.root->declarations[0]);
    if (variable == nullptr || variable->initialValue == nullptr)
        return "NOT A VARIABLE WITH AN INITIAL VALUE";
    StringBuilder builder;
    dumpCSTNode(variable->initialValue->value, *tree.tokenList, CSTDumpOptions(), builder);
    return builder.produceString();
}

/// Get the diagnostic IDs of the diagnostics that the lexer and the parser report for
/// the source unit whose text is `text`, as `getDiagnosticIDs` of `unit-test-support.h`
/// gives them.
///
String getDiagnosticIDsOfSourceUnit(UnownedStringSlice text)
{
    const ParsedModule parsed(text);
    const String problem = parsed.findProblem();
    if (problem.getLength() > 0)
        return problem;
    return SlangRemasteredUnitTest::getDiagnosticIDs(parsed.sink);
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
    const ParsedModule parsed(text);
    const String problem = parsed.findProblem();
    if (problem.getLength() > 0)
        return problem;

    const SyntaxTree& tree = parsed.getTree();
    StringBuilder builder;
    for (const SkippedTokenRange& range : tree.skippedRanges)
    {
        if (builder.getLength() > 0)
            builder << " | ";
        for (TokenIndex tokenIndex = range.firstToken; tokenIndex <= range.lastToken; ++tokenIndex)
        {
            if (tokenIndex > range.firstToken)
                builder.appendChar(' ');
            builder.append(tree.tokenList->tokens[tokenIndex].getSpelling());
        }
    }
    return builder.produceString();
}

/// Render the mixed-position uses of the source unit whose text is `text`: for each
/// use, the spelling of its token, a colon, and `keyword` or `name` for what the
/// parser took the token as, with a space between two uses.
///
String renderMixedPositionUses(UnownedStringSlice text)
{
    const ParsedModule parsed(text);
    const String problem = parsed.findProblem();
    if (problem.getLength() > 0)
        return problem;

    StringBuilder builder;
    for (const MixedPositionUse& use : parsed.sourceUnits[0].mixedPositionUses)
    {
        if (builder.getLength() > 0)
            builder.appendChar(' ');
        builder.append(parsed.tokenLists[0].tokens[use.token].getSpelling());
        builder.append(use.wasTakenAsKeyword ? ":keyword" : ":name");
    }
    return builder.produceString();
}

} // namespace

/// Check that `function`, applied to the string literal `text`, returns `expected`.
///
#define CHECK_PARSER(function, text, expected)           \
    checkEqual(                                          \
        function(UnownedStringSlice::fromLiteral(text)), \
        expected,                                        \
        #function "(" #text ")",                         \
        __FILE__,                                        \
        __LINE__)

//
// # Source Units
//

// The test `parserParsesHeadOfSourceUnit` checks the four declarations of the head of a
// source unit, and that the parser reports one that stands out of the order that the
// grammar gives them, or outside module scope, and still parses it.
//
SLANG_UNIT_TEST(parserParsesHeadOfSourceUnit, NoRenderApi)
{
    CHECK_PARSER(renderDeclarations, "", "");
    CHECK_PARSER(renderDeclarations, "module m;", "(ModuleDeclaration name:m)");
    CHECK_PARSER(
        renderDeclarations,
        "implementing m.n;",
        "(ImplementingDeclaration module:(ModuleNameReference name:m.n))");
    CHECK_PARSER(
        renderDeclarations,
        "include \"a/b\";",
        "(IncludeDeclaration module:(ModulePathReference path:\"a/b\"))");
    CHECK_PARSER(
        renderDeclarations,
        "include a.b;",
        "(IncludeDeclaration module:(ModuleNameReference name:a.b))");
    CHECK_PARSER(
        renderDeclarations,
        "import a.b;",
        "(ImportDeclaration module:(ModuleNameReference name:a.b))");

    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "module m; include a; import b; func f();", "");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "import b; import c;", "");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "func f(); module m;", "20211");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "import a; include b;", "20211");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "include a; module m;", "20211");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "struct S { import a; }", "20211");
    CHECK_PARSER(
        renderDeclarations,
        "func f(); module m;",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause))) (ModuleDeclaration name:m)");
}

// The test `parserParsesModifiers` checks the three forms of modifier: an attribute, a
// rate modifier, and a keyword.
//
SLANG_UNIT_TEST(parserParsesModifiers, NoRenderApi)
{
    CHECK_PARSER(
        renderDeclarations,
        "public static func f();",
        "(FunctionDeclaration modifiers:[(VisibilityModifier keyword:public) "
        "(StaticModifier)] name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)))");
    CHECK_PARSER(
        renderDeclarations,
        "[A] [B.C(1, x)] func f();",
        "(FunctionDeclaration modifiers:[(Attribute name:A) (Attribute name:B.C "
        "arguments:(AttributeArgumentsClause arguments:[(PositionalArgument "
        "value:(LiteralTerm literal:1)) (PositionalArgument value:(NameTerm name:x))]))] "
        "name:f signature:(FunctionSignature parameters:(ParametersClause)))");
    CHECK_PARSER(
        renderDeclarations,
        "@uniform var x : int;",
        "(VariableDeclaration modifiers:[(RateModifier name:uniform)] "
        "variableKeyword:var name:x typeAscription:(TypeAscriptionClause type:(NameTerm "
        "name:int)))");
    CHECK_PARSER(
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
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "[A, B] func f();", "20212");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "@ uniform var x : int;", "20206");
}

//
// # Declarations
//

// The test `parserParsesFunctionDeclarations` checks the declarations that have a
// function signature, and the two ways in which such a declaration ends.
//
SLANG_UNIT_TEST(parserParsesFunctionDeclarations, NoRenderApi)
{
    CHECK_PARSER(
        renderDeclarations,
        "func f();",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)))");
    CHECK_PARSER(
        renderDeclarations,
        "func f(a : int, label b : float = 1.0) -> int { }",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration name:a "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int))) "
        "(ParameterDeclaration externalLabel:label name:b "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:float)) "
        "defaultValue:(DefaultValueClause value:(LiteralTerm literal:1.0)))]) "
        "resultType:(ResultTypeClause type:(NameTerm name:int))) body:(BlockStatement))");
    CHECK_PARSER(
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
    CHECK_PARSER(
        renderDeclarations,
        "entry_point main() { }",
        "(EntryPointDeclaration name:main signature:(FunctionSignature "
        "parameters:(ParametersClause)) body:(BlockStatement))");

    // The name of a function can be an operator, whatever its fixity.
    //
    CHECK_PARSER(
        renderDeclarations,
        "func +(a : T, b : T) -> T;",
        "(FunctionDeclaration name:+ signature:(FunctionSignature "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration name:a "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:T))) "
        "(ParameterDeclaration name:b typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:T)))]) resultType:(ResultTypeClause type:(NameTerm "
        "name:T))))");

    // A block after the `;` of a function is most likely its body, which the legacy
    // language cannot have either.
    //
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "func f() { }", "");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "func f();\n{ }", "20102");

    // A declaration that stops early has nodes that are missing in place of what the
    // grammar requires.
    //
    CHECK_PARSER(
        renderDeclarations,
        "func f",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause missing)))");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "func f", "20001");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "func (a : int);", "20001");
}

// The test `parserParsesVariableDeclarations` checks the declarations of variables and
// of program parameters.
//
SLANG_UNIT_TEST(parserParsesVariableDeclarations, NoRenderApi)
{
    CHECK_PARSER(
        renderDeclarations,
        "let x = 1;",
        "(VariableDeclaration variableKeyword:let name:x "
        "initialValue:(InitialValueClause value:(LiteralTerm literal:1)))");
    CHECK_PARSER(
        renderDeclarations,
        "var y : int;",
        "(VariableDeclaration variableKeyword:var name:y "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int)))");
    CHECK_PARSER(
        renderDeclarations,
        "var z : int = 2;",
        "(VariableDeclaration variableKeyword:var name:z "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int)) "
        "initialValue:(InitialValueClause value:(LiteralTerm literal:2)))");
    CHECK_PARSER(
        renderDeclarations,
        "param p : Texture;",
        "(ProgramParameterDeclaration name:p typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:Texture)))");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "let x = 1", "20001");
}

// The test `parserParsesTypeDeclarations` checks the declarations of types, and the
// declarations that only the body of a type holds.
//
SLANG_UNIT_TEST(parserParsesTypeDeclarations, NoRenderApi)
{
    CHECK_PARSER(
        renderDeclarations,
        "struct S : I, J { var a : int; }",
        "(StructDeclaration name:S bases:(BasesClause bases:[(NameTerm name:I) (NameTerm "
        "name:J)]) body:(DeclarationBody declarations:[(VariableDeclaration "
        "variableKeyword:var name:a typeAscription:(TypeAscriptionClause type:(NameTerm "
        "name:int)))]))");
    CHECK_PARSER(
        renderDeclarations,
        "interface I { associatedtype T : J; func f(); }",
        "(InterfaceDeclaration name:I body:(DeclarationBody "
        "declarations:[(AssociatedTypeDeclaration name:T bases:(BasesClause "
        "bases:[(NameTerm name:J)])) (FunctionDeclaration name:f "
        "signature:(FunctionSignature parameters:(ParametersClause)))]))");
    CHECK_PARSER(
        renderDeclarations,
        "extension S : I { }",
        "(ExtensionDeclaration extendedType:(NameTerm name:S) bases:(BasesClause "
        "bases:[(NameTerm name:I)]) body:(DeclarationBody))");
    CHECK_PARSER(
        renderDeclarations,
        "extension<T> Array<T> { }",
        "(ExtensionDeclaration genericParameters:(GenericParametersClause "
        "parameters:[(GenericTypeParameter name:T)]) extendedType:(NameTerm name:Array "
        "genericArguments:(GenericArgumentsClause arguments:[(PositionalArgument "
        "value:(NameTerm name:T))])) body:(DeclarationBody))");
    CHECK_PARSER(
        renderDeclarations,
        "typealias A = B<int>;",
        "(TypeAliasDeclaration name:A type:(NameTerm name:B "
        "genericArguments:(GenericArgumentsClause arguments:[(PositionalArgument "
        "value:(NameTerm name:int))])))");
    CHECK_PARSER(
        renderDeclarations,
        "struct S { init(a : int) { } }",
        "(StructDeclaration name:S body:(DeclarationBody "
        "declarations:[(ConstructorDeclaration signature:(FunctionSignature "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration name:a "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int)))])) "
        "body:(BlockStatement))]))");
    CHECK_PARSER(
        renderDeclarations,
        "struct S { subscript(i : int) -> int { get; set; } }",
        "(StructDeclaration name:S body:(DeclarationBody "
        "declarations:[(SubscriptDeclaration signature:(FunctionSignature "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration name:i "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int)))]) "
        "resultType:(ResultTypeClause type:(NameTerm name:int))) body:(AccessorBody "
        "accessors:[(AccessorDeclaration accessorKeyword:get) (AccessorDeclaration "
        "accessorKeyword:set)]))]))");
    CHECK_PARSER(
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

    // An accessor body is written out, with at least one accessor.
    //
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "struct S { property p : int { } }", "20001");

    // The `;` that the legacy language requires after the `}` of a type ends no
    // declaration.
    //
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "struct S { };", "20203");
    CHECK_PARSER(
        renderDeclarations,
        "struct S { };",
        "(StructDeclaration name:S body:(DeclarationBody))");
}

// The test `parserParsesEnumDeclarations` checks the two forms of the body of an
// `enum`, of which the first entry of the body chooses one.
//
SLANG_UNIT_TEST(parserParsesEnumDeclarations, NoRenderApi)
{
    CHECK_PARSER(
        renderDeclarations,
        "enum E { A, B = 1, }",
        "(EnumDeclaration name:E caseListBody:(EnumCaseListBody cases:[(EnumCase name:A) "
        "(EnumCase name:B initialValue:(InitialValueClause value:(LiteralTerm "
        "literal:1)))]))");
    CHECK_PARSER(
        renderDeclarations,
        "enum E { [X] A }",
        "(EnumDeclaration name:E caseListBody:(EnumCaseListBody cases:[(EnumCase "
        "modifiers:[(Attribute name:X)] name:A)]))");
    CHECK_PARSER(
        renderDeclarations,
        "enum E : int { case A; case B = 2; func f(); }",
        "(EnumDeclaration name:E bases:(BasesClause bases:[(NameTerm name:int)]) "
        "declarationBody:(DeclarationBody declarations:[(EnumCaseDeclaration name:A) "
        "(EnumCaseDeclaration name:B initialValue:(InitialValueClause value:(LiteralTerm "
        "literal:2))) (FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)))]))");
    CHECK_PARSER(
        renderDeclarations,
        "enum E { }",
        "(EnumDeclaration name:E declarationBody:(DeclarationBody))");

    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "enum E { A, case B; }", "20215");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "enum E { case A; B }", "20215");
}

// The test `parserParsesGenericParameters` checks the three forms of generic
// parameter, and that a name to be bound comes before a keyword.
//
SLANG_UNIT_TEST(parserParsesGenericParameters, NoRenderApi)
{
    CHECK_PARSER(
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
    CHECK_PARSER(
        renderDeclarations,
        "func f<let, each : I>();",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "genericParameters:(GenericParametersClause parameters:[(GenericTypeParameter "
        "name:let) (GenericTypeParameter name:each typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:I)))]) parameters:(ParametersClause)))");

    // The `<` of a generic list touches what stands before it.
    //
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "struct S<T> { }", "");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "struct S <T> { }", "20205");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "extension <T> S { }", "20205");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "func + <T>(a : T);", "");

    // A generic parameters clause has at least one parameter.
    //
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "func f<>();", "20001");
}

// The test `parserParsesWhereClauses` checks the two forms of proposition.
//
SLANG_UNIT_TEST(parserParsesWhereClauses, NoRenderApi)
{
    CHECK_PARSER(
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
    CHECK_PARSER(renderTerm, "1", "(LiteralTerm literal:1)");
    CHECK_PARSER(renderTerm, "1.5", "(LiteralTerm literal:1.5)");
    CHECK_PARSER(renderTerm, "\"s\"", "(LiteralTerm literal:\"s\")");
    CHECK_PARSER(renderTerm, "'c'", "(LiteralTerm literal:'c')");
    CHECK_PARSER(renderTerm, "x", "(NameTerm name:x)");
    CHECK_PARSER(
        renderTerm,
        "x<int>",
        "(NameTerm name:x genericArguments:(GenericArgumentsClause "
        "arguments:[(PositionalArgument value:(NameTerm name:int))]))");
    CHECK_PARSER(renderTerm, "this", "(KeywordTerm keyword:this)");
    CHECK_PARSER(renderTerm, "none", "(KeywordTerm keyword:none)");

    // The lexer makes an opening angle bracket of a `<` that touches what follows it,
    // and the grammar also requires the bracket to touch the name.
    //
    CHECK_PARSER(getDiagnosticIDsOfTerm, "x <int>(1)", "20205");

    // A `_` is no term, and a token that begins no term leaves an error term.
    //
    CHECK_PARSER(getDiagnosticIDsOfTerm, "_", "20213");
    CHECK_PARSER(renderTerm, "_", "(ErrorTerm)");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "", "20001");
    CHECK_PARSER(renderTerm, "", "(ErrorTerm)");
}

// The test `parserParsesParenthesesAndTuples` checks that the number of terms between
// parentheses, and a comma after one term, decide what the parentheses are.
//
SLANG_UNIT_TEST(parserParsesParenthesesAndTuples, NoRenderApi)
{
    CHECK_PARSER(renderTerm, "(x)", "(ParenthesizedTerm term:(NameTerm name:x))");
    CHECK_PARSER(renderTerm, "()", "(TupleTerm)");
    CHECK_PARSER(
        renderTerm,
        "(a, b)",
        "(TupleTerm elements:[(NameTerm name:a) (NameTerm name:b)])");
    CHECK_PARSER(
        renderTerm,
        "(a, b,)",
        "(TupleTerm elements:[(NameTerm name:a) (NameTerm name:b)])");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "(a, b,)", "");
    CHECK_PARSER(renderTerm, "(a,)", "(TupleTerm elements:[(NameTerm name:a)])");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "(a,)", "20208");
}

// The test `parserParsesPostfixTerms` checks member accesses, calls, subscripts and
// postfix operators, each of which applies to everything before it.
//
SLANG_UNIT_TEST(parserParsesPostfixTerms, NoRenderApi)
{
    CHECK_PARSER(renderTerm, "a.b", "(MemberTerm base:(NameTerm name:a) name:b)");
    CHECK_PARSER(
        renderTerm,
        "a.b<int>.c",
        "(MemberTerm base:(MemberTerm base:(NameTerm name:a) name:b "
        "genericArguments:(GenericArgumentsClause arguments:[(PositionalArgument "
        "value:(NameTerm name:int))])) name:c)");
    CHECK_PARSER(
        renderTerm,
        "f(a, b)",
        "(CallTerm callee:(NameTerm name:f) arguments:(CallArgumentsClause "
        "arguments:[(PositionalArgument value:(NameTerm name:a)) (PositionalArgument "
        "value:(NameTerm name:b))]))");
    CHECK_PARSER(
        renderTerm,
        "a[i]",
        "(SubscriptTerm base:(NameTerm name:a) arguments:(SubscriptArgumentsClause "
        "arguments:[(PositionalArgument value:(NameTerm name:i))]))");
    CHECK_PARSER(
        renderTerm,
        "a++",
        "(PostfixOperatorTerm operand:(NameTerm name:a) operatorToken:++)");
    CHECK_PARSER(
        renderTerm,
        "a.b(c)[d]++",
        "(PostfixOperatorTerm operand:(SubscriptTerm base:(CallTerm callee:(MemberTerm "
        "base:(NameTerm name:a) name:b) arguments:(CallArgumentsClause "
        "arguments:[(PositionalArgument value:(NameTerm name:c))])) "
        "arguments:(SubscriptArgumentsClause arguments:[(PositionalArgument "
        "value:(NameTerm name:d))])) operatorToken:++)");

    // The language reserves a number after a `.`, and a `?` after a term.
    //
    CHECK_PARSER(getDiagnosticIDsOfTerm, "t.0", "20209");
    CHECK_PARSER(renderTerm, "t.0", "(MemberTerm base:(NameTerm name:t) name:<missing>)");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "var o : int? = none;", "20210");
    CHECK_PARSER(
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
    CHECK_PARSER(
        renderTerm,
        "-a",
        "(PrefixOperatorTerm operatorToken:- operand:(NameTerm name:a))");
    CHECK_PARSER(
        renderTerm,
        "!-a",
        "(PrefixOperatorTerm operatorToken:! operand:(PrefixOperatorTerm operatorToken:- "
        "operand:(NameTerm name:a)))");
    CHECK_PARSER(
        renderTerm,
        "-a.b",
        "(PrefixOperatorTerm operatorToken:- operand:(MemberTerm base:(NameTerm name:a) "
        "name:b))");
    CHECK_PARSER(
        renderTerm,
        "try f()",
        "(TryTerm operand:(CallTerm callee:(NameTerm name:f) "
        "arguments:(CallArgumentsClause)))");
    CHECK_PARSER(renderTerm, "each T", "(EachTerm operand:(NameTerm name:T))");
    CHECK_PARSER(
        renderTerm,
        "a - -b",
        "(InfixTerm left:(NameTerm name:a) operatorToken:- right:(PrefixOperatorTerm "
        "operatorToken:- operand:(NameTerm name:b)))");

    // An operator token with space on both sides is infix, and one with space only
    // before it is prefix. The parser reports a token whose fixity does not fit its
    // place, and goes by the place.
    //
    CHECK_PARSER(getDiagnosticIDsOfTerm, "- a", "20201");
    CHECK_PARSER(
        renderTerm,
        "- a",
        "(PrefixOperatorTerm operatorToken:- operand:(NameTerm name:a))");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a -b", "20201");
    CHECK_PARSER(
        renderTerm,
        "a -b",
        "(InfixTerm left:(NameTerm name:a) operatorToken:- right:(NameTerm name:b))");

    // An operator that the grammar does not have with the fixity of its place is
    // skipped.
    //
    CHECK_PARSER(getDiagnosticIDsOfTerm, "^a", "20202");
    CHECK_PARSER(renderTerm, "^a", "(NameTerm name:a)");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a ! b", "20202");
}

// The test `parserGivesInfixOperatorsPrecedence` checks the levels of the infix
// operators, and that the operators of one level associate to the left.
//
SLANG_UNIT_TEST(parserGivesInfixOperatorsPrecedence, NoRenderApi)
{
    CHECK_PARSER(
        renderTerm,
        "a + b * c",
        "(InfixTerm left:(NameTerm name:a) operatorToken:+ right:(InfixTerm "
        "left:(NameTerm name:b) operatorToken:* right:(NameTerm name:c)))");
    CHECK_PARSER(
        renderTerm,
        "a * b + c",
        "(InfixTerm left:(InfixTerm left:(NameTerm name:a) operatorToken:* "
        "right:(NameTerm name:b)) operatorToken:+ right:(NameTerm name:c))");
    CHECK_PARSER(
        renderTerm,
        "a - b - c",
        "(InfixTerm left:(InfixTerm left:(NameTerm name:a) operatorToken:- "
        "right:(NameTerm name:b)) operatorToken:- right:(NameTerm name:c))");
    CHECK_PARSER(
        renderTerm,
        "a || b && c",
        "(InfixTerm left:(NameTerm name:a) operatorToken:|| right:(InfixTerm "
        "left:(NameTerm name:b) operatorToken:&& right:(NameTerm name:c)))");
    CHECK_PARSER(
        renderTerm,
        "a == b && c < d",
        "(InfixTerm left:(InfixTerm left:(NameTerm name:a) operatorToken:== "
        "right:(NameTerm name:b)) operatorToken:&& right:(InfixTerm left:(NameTerm "
        "name:c) operatorToken:< right:(NameTerm name:d)))");
    CHECK_PARSER(
        renderTerm,
        "a + b << c",
        "(InfixTerm left:(InfixTerm left:(NameTerm name:a) operatorToken:+ "
        "right:(NameTerm name:b)) operatorToken:<< right:(NameTerm name:c))");
    CHECK_PARSER(
        renderTerm,
        "a * (b + c)",
        "(InfixTerm left:(NameTerm name:a) operatorToken:* right:(ParenthesizedTerm "
        "term:(InfixTerm left:(NameTerm name:b) operatorToken:+ right:(NameTerm "
        "name:c))))");
}

// The test `parserReportsMixesThatNeedParentheses` checks the relation that says which
// two infix operators cannot stand together without parentheses. The relation is
// ordered: `a & b * c` needs parentheses, and `a * b & c` does not.
//
SLANG_UNIT_TEST(parserReportsMixesThatNeedParentheses, NoRenderApi)
{
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a + b * c", "");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a - b - c", "");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a || b && c", "");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a == b && c < d", "");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a + b << c", "20200");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a << b + c", "20200");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a << b << c", "20200");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a < b < c", "20200");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a < b == c", "20200");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a & b == c", "20200");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a & b * c", "20200");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a * b & c", "");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a | b ^ c", "20200");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a ^ b | c", "");

    // Parentheses around an operand take it out of the rule.
    //
    CHECK_PARSER(getDiagnosticIDsOfTerm, "(a & b) == c", "");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a << (b << c)", "");

    // Each pair of a longer term is tested.
    //
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a < b < c < d", "20200 20200");
}

// The test `parserParsesConditionalsAndCompoundAssignments` checks the two levels below
// the infix operators, both of which associate to the right.
//
SLANG_UNIT_TEST(parserParsesConditionalsAndCompoundAssignments, NoRenderApi)
{
    CHECK_PARSER(
        renderTerm,
        "a ? b : c",
        "(ConditionalTerm condition:(NameTerm name:a) thenTerm:(NameTerm name:b) "
        "elseTerm:(NameTerm name:c))");
    CHECK_PARSER(
        renderTerm,
        "a ? b : c ? d : e",
        "(ConditionalTerm condition:(NameTerm name:a) thenTerm:(NameTerm name:b) "
        "elseTerm:(ConditionalTerm condition:(NameTerm name:c) thenTerm:(NameTerm "
        "name:d) elseTerm:(NameTerm name:e)))");
    CHECK_PARSER(
        renderTerm,
        "a || b ? c : d",
        "(ConditionalTerm condition:(InfixTerm left:(NameTerm name:a) operatorToken:|| "
        "right:(NameTerm name:b)) thenTerm:(NameTerm name:c) elseTerm:(NameTerm name:d))");
    CHECK_PARSER(
        renderTerm,
        "a += b",
        "(InfixTerm left:(NameTerm name:a) operatorToken:+= right:(NameTerm name:b))");
    CHECK_PARSER(
        renderTerm,
        "a += b -= c",
        "(InfixTerm left:(NameTerm name:a) operatorToken:+= right:(InfixTerm "
        "left:(NameTerm name:b) operatorToken:-= right:(NameTerm name:c)))");

    // The productions and the languages that the grammar follows disagree about a
    // conditional before a compound assignment, so the conditional needs parentheses.
    //
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a ? b : c += d", "20217");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "(a ? b : c) += d", "");
    CHECK_PARSER(getDiagnosticIDsOfTerm, "a ? b : (c += d)", "");
}

// The test `parserParsesLambdasAndFunctionTypes` checks the terms that the token after
// a pair of parentheses selects, and the keywords that take a whole term.
//
SLANG_UNIT_TEST(parserParsesLambdasAndFunctionTypes, NoRenderApi)
{
    CHECK_PARSER(
        renderTerm,
        "(a, b : int) => a + b",
        "(LambdaTerm parameters:(LambdaParametersClause parameters:[(LambdaParameter "
        "name:a) (LambdaParameter name:b typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:int)))]) expressionBody:(InfixTerm left:(NameTerm name:a) "
        "operatorToken:+ right:(NameTerm name:b)))");
    CHECK_PARSER(
        renderTerm,
        "() => { return 1; }",
        "(LambdaTerm parameters:(LambdaParametersClause) blockBody:(BlockStatement "
        "statements:[(ReturnStatement value:(LiteralTerm literal:1))]))");
    CHECK_PARSER(
        renderTerm,
        "(int, float) -> bool",
        "(FunctionTypeTerm parameterTypes:(ParameterTypesClause types:[(NameTerm "
        "name:int) (NameTerm name:float)]) resultType:(NameTerm name:bool))");
    CHECK_PARSER(
        renderTerm,
        "int -> float -> bool",
        "(FunctionTypeTerm parameterType:(NameTerm name:int) "
        "resultType:(FunctionTypeTerm parameterType:(NameTerm name:float) "
        "resultType:(NameTerm name:bool)))");
    CHECK_PARSER(
        renderTerm,
        "(int) throws E -> float",
        "(FunctionTypeTerm parameterTypes:(ParameterTypesClause types:[(NameTerm "
        "name:int)]) effects:[(ThrowsClause errorType:(NameTerm name:E))] "
        "resultType:(NameTerm name:float))");
    CHECK_PARSER(
        renderTerm,
        "inout int",
        "(PassingModeTerm passingMode:inout type:(NameTerm name:int))");
    CHECK_PARSER(renderTerm, "throw e", "(ThrowTerm error:(NameTerm name:e))");
    CHECK_PARSER(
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
    CHECK_PARSER(renderStatements, "", "");
    CHECK_PARSER(renderStatements, "{ }", "(BlockStatement)");
    CHECK_PARSER(
        renderStatements,
        "{ { } f(); }",
        "(BlockStatement statements:[(BlockStatement) (ExpressionStatement "
        "expression:(CallTerm callee:(NameTerm name:f) "
        "arguments:(CallArgumentsClause)))])");
    CHECK_PARSER(
        renderStatements,
        "let x = 1;",
        "(BindingStatement binding:(Binding variableKeyword:let "
        "pattern:(NameBindingPattern name:x) initialValue:(InitialValueClause "
        "value:(LiteralTerm literal:1))))");
    CHECK_PARSER(
        renderStatements,
        "var (a, b : int) = t;",
        "(BindingStatement binding:(Binding variableKeyword:var "
        "pattern:(TupleBindingPattern elements:[(NameBindingPattern name:a) "
        "(NameBindingPattern name:b typeAscription:(TypeAscriptionClause type:(NameTerm "
        "name:int)))]) initialValue:(InitialValueClause value:(NameTerm name:t))))");
    CHECK_PARSER(
        renderStatements,
        "let _ = f();",
        "(BindingStatement binding:(Binding variableKeyword:let "
        "pattern:(NameBindingPattern name:_) initialValue:(InitialValueClause "
        "value:(CallTerm callee:(NameTerm name:f) arguments:(CallArgumentsClause)))))");
    CHECK_PARSER(
        renderStatements,
        "static let x = 1;",
        "(BindingStatement modifiers:[(StaticModifier)] binding:(Binding "
        "variableKeyword:let pattern:(NameBindingPattern name:x) "
        "initialValue:(InitialValueClause value:(LiteralTerm literal:1))))");

    // A tuple pattern has two or more elements.
    //
    CHECK_PARSER(getDiagnosticIDsOfStatements, "let (p) = e;", "20208");
    CHECK_PARSER(getDiagnosticIDsOfStatements, "let () = e;", "20001");

    // A `;` ends no statement by itself, and the only declaration among statements is
    // a binding.
    //
    CHECK_PARSER(getDiagnosticIDsOfStatements, ";", "20204");
    CHECK_PARSER(
        renderStatements,
        "; f();",
        "(ErrorStatement) (ExpressionStatement expression:(CallTerm callee:(NameTerm "
        "name:f) arguments:(CallArgumentsClause)))");
    CHECK_PARSER(getDiagnosticIDsOfStatements, "func g() { }", "30102");
    CHECK_PARSER(getDiagnosticIDsOfStatements, "struct S { var a : int; }", "30102");
    CHECK_PARSER(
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
    CHECK_PARSER(
        renderStatements,
        "a = b;",
        "(AssignmentStatement assignment:(Assignment target:(NameTerm name:a) "
        "value:(NameTerm name:b)))");
    CHECK_PARSER(
        renderStatements,
        "a.b[c] = d + e;",
        "(AssignmentStatement assignment:(Assignment target:(SubscriptTerm "
        "base:(MemberTerm base:(NameTerm name:a) name:b) "
        "arguments:(SubscriptArgumentsClause arguments:[(PositionalArgument "
        "value:(NameTerm name:c))])) value:(InfixTerm left:(NameTerm name:d) "
        "operatorToken:+ right:(NameTerm name:e))))");
    CHECK_PARSER(
        renderStatements,
        "f(x);",
        "(ExpressionStatement expression:(CallTerm callee:(NameTerm name:f) "
        "arguments:(CallArgumentsClause arguments:[(PositionalArgument value:(NameTerm "
        "name:x))])))");
    CHECK_PARSER(
        renderStatements,
        "a += 1;",
        "(ExpressionStatement expression:(InfixTerm left:(NameTerm name:a) "
        "operatorToken:+= right:(LiteralTerm literal:1)))");

    // An assignment is a statement, and no part of an expression.
    //
    CHECK_PARSER(getDiagnosticIDsOfStatements, "a = b = c;", "20207");
    CHECK_PARSER(getDiagnosticIDsOfStatements, "if (a = b) { }", "20207");
    CHECK_PARSER(getDiagnosticIDsOfStatements, "f(a = b);", "20207");

    // A conditional before the `=` needs parentheses, as before a compound assignment.
    //
    CHECK_PARSER(getDiagnosticIDsOfStatements, "a ? b : c = d;", "20217");
    CHECK_PARSER(getDiagnosticIDsOfStatements, "(a ? b : c) = d;", "");
}

// The test `parserParsesConditionalStatements` checks `if` and `switch` statements, and
// the conditions and patterns that they hold.
//
SLANG_UNIT_TEST(parserParsesConditionalStatements, NoRenderApi)
{
    CHECK_PARSER(
        renderStatements,
        "if (a) b; else c;",
        "(IfStatement condition:(ConditionClause condition:(ExpressionCondition "
        "expression:(NameTerm name:a))) body:(ExpressionStatement expression:(NameTerm "
        "name:b)) elseClause:(ElseClause body:(ExpressionStatement expression:(NameTerm "
        "name:c))))");
    CHECK_PARSER(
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
    CHECK_PARSER(
        renderStatements,
        "if (a) if (b) c; else d;",
        "(IfStatement condition:(ConditionClause condition:(ExpressionCondition "
        "expression:(NameTerm name:a))) body:(IfStatement condition:(ConditionClause "
        "condition:(ExpressionCondition expression:(NameTerm name:b))) "
        "body:(ExpressionStatement expression:(NameTerm name:c)) elseClause:(ElseClause "
        "body:(ExpressionStatement expression:(NameTerm name:d)))))");

    CHECK_PARSER(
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
    CHECK_PARSER(renderStatements, "switch (x) { }", "(SwitchStatement subject:(NameTerm name:x))");

    // A label of a `switch` stands directly in the body of one, and the body begins
    // with a label.
    //
    CHECK_PARSER(getDiagnosticIDsOfStatements, "case 1: f();", "39999");
    CHECK_PARSER(getDiagnosticIDsOfStatements, "switch (x) { case 1: { default: f(); } }", "39999");
    CHECK_PARSER(
        renderStatements,
        "case 1: f();",
        "(SwitchLabelStatement label:(CaseLabel pattern:(ExpressionMatchingPattern "
        "expression:(LiteralTerm literal:1)))) (ExpressionStatement expression:(CallTerm "
        "callee:(NameTerm name:f) arguments:(CallArgumentsClause)))");
    CHECK_PARSER(getDiagnosticIDsOfStatements, "switch (x) { f(); case 1: g(); }", "20001");
    CHECK_PARSER(
        renderStatements,
        "switch (x) { f(); case 1: g(); }",
        "(SwitchStatement subject:(NameTerm name:x) cases:[(SwitchCase "
        "statements:[(ExpressionStatement expression:(CallTerm callee:(NameTerm name:f) "
        "arguments:(CallArgumentsClause)))]) (SwitchCase labels:[(CaseLabel "
        "pattern:(ExpressionMatchingPattern expression:(LiteralTerm literal:1)))] "
        "statements:[(ExpressionStatement expression:(CallTerm callee:(NameTerm name:g) "
        "arguments:(CallArgumentsClause)))])])");

    CHECK_PARSER(getDiagnosticIDsOfStatements, "if a { }", "20001");
    CHECK_PARSER(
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
    CHECK_PARSER(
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
    CHECK_PARSER(renderStatements, "for (;;) { }", "(CStyleForStatement body:(BlockStatement))");
    CHECK_PARSER(
        renderStatements,
        "for (i = 0; ; i = i + 1) { }",
        "(CStyleForStatement initializer:(AssignmentForAction assignment:(Assignment "
        "target:(NameTerm name:i) value:(LiteralTerm literal:0))) "
        "step:(AssignmentForAction assignment:(Assignment target:(NameTerm name:i) "
        "value:(InfixTerm left:(NameTerm name:i) operatorToken:+ right:(LiteralTerm "
        "literal:1)))) body:(BlockStatement))");
    CHECK_PARSER(
        renderStatements,
        "for (x in xs) f(x);",
        "(ForInStatement pattern:(NameBindingPattern name:x) inClause:(InClause "
        "sequence:(NameTerm name:xs)) body:(ExpressionStatement expression:(CallTerm "
        "callee:(NameTerm name:f) arguments:(CallArgumentsClause "
        "arguments:[(PositionalArgument value:(NameTerm name:x))]))))");
    CHECK_PARSER(
        renderStatements,
        "for ((a, b) in pairs) { }",
        "(ForInStatement pattern:(TupleBindingPattern elements:[(NameBindingPattern "
        "name:a) (NameBindingPattern name:b)]) inClause:(InClause sequence:(NameTerm "
        "name:pairs)) body:(BlockStatement))");
    CHECK_PARSER(
        renderStatements,
        "for (x in f(() => { g(); })) { }",
        "(ForInStatement pattern:(NameBindingPattern name:x) inClause:(InClause "
        "sequence:(CallTerm callee:(NameTerm name:f) arguments:(CallArgumentsClause "
        "arguments:[(PositionalArgument value:(LambdaTerm "
        "parameters:(LambdaParametersClause) blockBody:(BlockStatement "
        "statements:[(ExpressionStatement expression:(CallTerm callee:(NameTerm name:g) "
        "arguments:(CallArgumentsClause)))])))]))) body:(BlockStatement))");
    CHECK_PARSER(
        renderStatements,
        "while (c) { }",
        "(WhileStatement condition:(ConditionClause condition:(ExpressionCondition "
        "expression:(NameTerm name:c))) body:(BlockStatement))");
    CHECK_PARSER(
        renderStatements,
        "while (let x = next()) { }",
        "(WhileStatement condition:(ConditionClause condition:(OptionalBindingCondition "
        "binding:(Binding variableKeyword:let pattern:(NameBindingPattern name:x) "
        "initialValue:(InitialValueClause value:(CallTerm callee:(NameTerm name:next) "
        "arguments:(CallArgumentsClause)))))) body:(BlockStatement))");
    CHECK_PARSER(
        renderStatements,
        "do { } while (c);",
        "(DoWhileStatement body:(BlockStatement) whileClause:(DoWhileClause "
        "condition:(NameTerm name:c)))");
    CHECK_PARSER(
        renderStatements,
        "do f(); catch (e : E) { } catch { }",
        "(DoCatchStatement body:(ExpressionStatement expression:(CallTerm "
        "callee:(NameTerm name:f) arguments:(CallArgumentsClause))) "
        "catchClauses:[(CatchClause parameters:(ParametersClause "
        "parameters:[(ParameterDeclaration name:e typeAscription:(TypeAscriptionClause "
        "type:(NameTerm name:E)))]) body:(BlockStatement)) (CatchClause "
        "body:(BlockStatement))])");

    // The variable of a `for`-`in` loop is declared by its name alone, and a name to
    // be bound comes before a keyword, so the `let` of `let in xs` is the variable.
    //
    CHECK_PARSER(getDiagnosticIDsOfStatements, "for (let x in xs) { }", "20028");
    CHECK_PARSER(
        renderStatements,
        "for (let x in xs) { }",
        "(ForInStatement pattern:(NameBindingPattern name:x) inClause:(InClause "
        "sequence:(NameTerm name:xs)) body:(BlockStatement))");
    CHECK_PARSER(getDiagnosticIDsOfStatements, "for (let in xs) { }", "");

    CHECK_PARSER(getDiagnosticIDsOfStatements, "do { }", "20001");
    CHECK_PARSER(
        renderStatements,
        "do { }",
        "(DoWhileStatement body:(BlockStatement) whileClause:(DoWhileClause missing))");
}

// The test `parserParsesJumpsAndLabels` checks the statements that transfer control,
// `defer` statements, and labeled statements.
//
SLANG_UNIT_TEST(parserParsesJumpsAndLabels, NoRenderApi)
{
    CHECK_PARSER(renderStatements, "return;", "(ReturnStatement)");
    CHECK_PARSER(
        renderStatements,
        "return x + 1;",
        "(ReturnStatement value:(InfixTerm left:(NameTerm name:x) operatorToken:+ "
        "right:(LiteralTerm literal:1)))");
    CHECK_PARSER(renderStatements, "break;", "(BreakStatement)");
    CHECK_PARSER(renderStatements, "break outer;", "(BreakStatement label:outer)");
    CHECK_PARSER(renderStatements, "continue;", "(ContinueStatement)");
    CHECK_PARSER(renderStatements, "discard;", "(DiscardStatement)");
    CHECK_PARSER(
        renderStatements,
        "defer f();",
        "(DeferStatement body:(ExpressionStatement expression:(CallTerm callee:(NameTerm "
        "name:f) arguments:(CallArgumentsClause))))");
    CHECK_PARSER(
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
    // A parameter hides a keyword in the body of its function, and nowhere else.
    //
    CHECK_PARSER(
        renderDeclarations,
        "func f(default : int) { default = 1; }",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration name:default "
        "typeAscription:(TypeAscriptionClause type:(NameTerm name:int)))])) "
        "body:(BlockStatement statements:[(AssignmentStatement assignment:(Assignment "
        "target:(NameTerm name:default) value:(LiteralTerm literal:1)))]))");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "func f(default : int) { default = 1; }", "");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "func f() { default: g(); }", "39999");
    CHECK_PARSER(
        renderStatements,
        "g(in x);",
        "(ExpressionStatement expression:(CallTerm callee:(NameTerm name:g) "
        "arguments:(CallArgumentsClause arguments:[(PositionalArgument "
        "value:(PassingModeTerm passingMode:in type:(NameTerm name:x)))])))");
    CHECK_PARSER(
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
    CHECK_PARSER(
        renderDeclarations,
        "func f() { return this; }",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)) body:(BlockStatement "
        "statements:[(ReturnStatement value:(KeywordTerm keyword:this))]))");
    CHECK_PARSER(
        renderDeclarations,
        "func f() { return this; } let this = 1;",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)) body:(BlockStatement "
        "statements:[(ReturnStatement value:(NameTerm name:this))])) "
        "(VariableDeclaration variableKeyword:let name:this "
        "initialValue:(InitialValueClause value:(LiteralTerm literal:1)))");
    CHECK_PARSER(
        renderDeclarations,
        "struct S { func f() { if = 1; } var if : int; }",
        "(StructDeclaration name:S body:(DeclarationBody "
        "declarations:[(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)) body:(BlockStatement "
        "statements:[(AssignmentStatement assignment:(Assignment target:(NameTerm "
        "name:if) value:(LiteralTerm literal:1)))])) (VariableDeclaration "
        "variableKeyword:var name:if typeAscription:(TypeAscriptionClause type:(NameTerm "
        "name:int)))]))");
    CHECK_PARSER(
        getDiagnosticIDsOfSourceUnit,
        "struct S { func f() { if = 1; } var if : int; }",
        "");

    // A binding hides a keyword from the end of its statement to the end of its block.
    //
    CHECK_PARSER(
        renderStatements,
        "{ let if = 1; if = 2; } if (c) { }",
        "(BlockStatement statements:[(BindingStatement binding:(Binding "
        "variableKeyword:let pattern:(NameBindingPattern name:if) "
        "initialValue:(InitialValueClause value:(LiteralTerm literal:1)))) "
        "(AssignmentStatement assignment:(Assignment target:(NameTerm name:if) "
        "value:(LiteralTerm literal:2)))]) (IfStatement condition:(ConditionClause "
        "condition:(ExpressionCondition expression:(NameTerm name:c))) "
        "body:(BlockStatement))");
    CHECK_PARSER(getDiagnosticIDsOfStatements, "{ let if = 1; if = 2; } if (c) { }", "");

    // Where the grammar allows only a name, as after a `.` or before the `:` of a
    // parameter, an identifier is a name without any lookup.
    //
    CHECK_PARSER(
        renderTerm,
        "a.if.else",
        "(MemberTerm base:(MemberTerm base:(NameTerm name:a) name:if) name:else)");
    CHECK_PARSER(
        renderDeclarations,
        "func f(if else : int);",
        "(FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause parameters:[(ParameterDeclaration externalLabel:if "
        "name:else typeAscription:(TypeAscriptionClause type:(NameTerm name:int)))])))");

    // The parser records each decision that a declaration of the source text could
    // change, for the phase that resolves names to check.
    //
    CHECK_PARSER(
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
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "garbage more; func f();", "20001");
    CHECK_PARSER(
        renderDeclarations,
        "garbage more; func f();",
        "(ErrorDeclaration) (FunctionDeclaration name:f signature:(FunctionSignature "
        "parameters:(ParametersClause)))");
    CHECK_PARSER(renderSkippedRanges, "garbage more; func f();", "garbage more ;");

    // A statement that lacks its `;` ends before the first token of the next line, and
    // tokens that fit nowhere on its own line are skipped.
    //
    CHECK_PARSER(getDiagnosticIDsOfStatements, "let x = 1\nlet y = 2;", "20001");
    CHECK_PARSER(
        renderStatements,
        "let x = 1\nlet y = 2;",
        "(BindingStatement binding:(Binding variableKeyword:let "
        "pattern:(NameBindingPattern name:x) initialValue:(InitialValueClause "
        "value:(LiteralTerm literal:1))) semicolon:<missing>) (BindingStatement "
        "binding:(Binding variableKeyword:let pattern:(NameBindingPattern name:y) "
        "initialValue:(InitialValueClause value:(LiteralTerm literal:2))))");
    CHECK_PARSER(getDiagnosticIDsOfStatements, "foo bar baz; x = 1;", "20001");
    CHECK_PARSER(
        renderStatements,
        "foo bar baz; x = 1;",
        "(ExpressionStatement expression:(NameTerm name:foo)) (AssignmentStatement "
        "assignment:(Assignment target:(NameTerm name:x) value:(LiteralTerm literal:1)))");

    // A token that begins no statement is skipped by itself.
    //
    CHECK_PARSER(getDiagnosticIDsOfStatements, ", f();", "20001");
    CHECK_PARSER(
        renderStatements,
        ", f();",
        "(ErrorStatement) (ExpressionStatement expression:(CallTerm callee:(NameTerm "
        "name:f) arguments:(CallArgumentsClause)))");

    // A bad item of a list costs that item, and what remains inside a pair of brackets
    // is skipped up to the closing bracket.
    //
    CHECK_PARSER(getDiagnosticIDsOfStatements, "f(a b, c);", "20001");
    CHECK_PARSER(
        renderStatements,
        "f(a b, c);",
        "(ExpressionStatement expression:(CallTerm callee:(NameTerm name:f) "
        "arguments:(CallArgumentsClause arguments:[(PositionalArgument value:(NameTerm "
        "name:a)) (PositionalArgument value:(NameTerm name:c))])))");
    CHECK_PARSER(getDiagnosticIDsOfSourceUnit, "func f(a : int b) { }", "20001");

    // The parser skips a token that the lexer has reported without a second
    // diagnostic, and reports a `$`, which no production takes.
    //
    CHECK_PARSER(getDiagnosticIDsOfStatements, "f(); ) g();", "10020");
    CHECK_PARSER(getDiagnosticIDsOfStatements, "a = $ 1;", "20214");
    CHECK_PARSER(
        renderStatements,
        "a = $ 1;",
        "(AssignmentStatement assignment:(Assignment target:(NameTerm name:a) "
        "value:(LiteralTerm literal:1)))");
}
