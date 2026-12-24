// unit-test-cst.cpp

//
// This file tests the concrete syntax tree of the remastered front end: the table of
// node classes of `slang-remastered-cst-classes.h`, the class queries of
// `slang-remastered-cst-nodes.h`, the dump of `slang-remastered-cst-dump.h`, and the
// verifier of `slang-remastered-cst-verifier.h`.
//
// The tests get their trees from the parser, through `ParsedModule` of
// `unit-test-support.h`. `unit-test-parser.cpp` tests which tree the parser builds for
// a text.
//

#include "slang-remastered/front-end-unit-test/unit-test-support.h"
#include "slang-remastered/front-end/cst/slang-remastered-cst-classes.h"
#include "slang-remastered/front-end/cst/slang-remastered-cst-dump.h"
#include "slang-remastered/front-end/cst/slang-remastered-cst-verifier.h"
#include "unit-test/slang-unit-test.h"

using namespace SlangRemastered;
using namespace SlangRemasteredUnitTest;

namespace
{

/// A visitor that records each field that `visitFields` passes to it, as the name of
/// the field, a colon, and the kind of the field, with a space between two fields. The
/// kind is the one of the function that `visitFields` called for the field.
///
struct FieldRecorder : CSTFieldVisitor
{
    StringBuilder record;

    void visitToken(const CSTFieldInfo& field, TokenIndex) override { add(field, "Token"); }
    void visitChild(const CSTFieldInfo& field, const CSTNode*) override { add(field, "Child"); }
    void visitList(const CSTFieldInfo& field, CSTList<CSTNode>) override { add(field, "List"); }
    void visitSeparatedList(const CSTFieldInfo& field, CSTSeparatedList<CSTNode>) override
    {
        add(field, "SeparatedList");
    }
    void visitSeparatedTokens(const CSTFieldInfo& field, CSTSeparatedTokens) override
    {
        add(field, "SeparatedTokens");
    }

private:
    void add(const CSTFieldInfo& field, const char* kind)
    {
        if (record.getLength() > 0)
            record.appendChar(' ');
        record << field.name << ":" << kind;
    }
};

/// Get the problem that `verifySyntaxTree` finds in `tree`, or an empty string when
/// the tree has every property that `verifySyntaxTree` checks.
///
String findProblemOfTree(const SyntaxTree& tree)
{
    StringBuilder problem;
    if (verifySyntaxTree(tree, problem))
        return String();
    return problem.produceString();
}

/// Get the node at `index` in `list`, as a node that a test can change. The nodes of a
/// tree are constant, and a test of the verifier breaks one on purpose.
///
template<typename T>
T* getMutableNode(CSTList<T> list, Index index)
{
    return const_cast<T*>(list[index]);
}

/// Remove the flag `flag` from `node`.
///
void removeFlag(const CSTNode* node, CSTNodeFlag::Enum flag)
{
    CSTNode* mutableNode = const_cast<CSTNode*>(node);
    mutableNode->flags = CSTNodeFlags(mutableNode->flags & ~flag);
}

/// Get the dump of the first declaration of the source unit whose text is `text`, with
/// the options `options`.
///
String dumpFirstDeclaration(UnownedStringSlice text, const CSTDumpOptions& options)
{
    const ParsedModule parsed(text);
    const SyntaxTree& tree = parsed.getTree();
    StringBuilder builder;
    dumpCSTNode(tree.root->declarations[0], *tree.tokenList, options, builder);
    return builder.produceString();
}

} // namespace

// The test `cstClassTableDescribesClasses` checks what the table of node classes says
// about a class, what `isSameOrContainedClass` says about a few pairs of classes, and
// that the count of the classes that a class contains stays inside the enumeration.
//
SLANG_UNIT_TEST(cstClassTableDescribesClasses, NoRenderApi)
{
    const CSTClassInfo& functionClass = getCSTClassInfo(CSTNodeClass::FunctionDeclaration);
    SLANG_CHECK(UnownedStringSlice(functionClass.name) == "FunctionDeclaration");
    SLANG_CHECK(!functionClass.isAbstract);
    SLANG_CHECK(functionClass.containedClassCount == 0);

    // The fields of a class are those of the classes that contain it, and then its
    // own, in the order of the schema.
    //
    StringBuilder fieldNames;
    for (const CSTFieldInfo& field : functionClass.getFields())
        fieldNames << field.name << " ";
    SLANG_CHECK(
        fieldNames.getUnownedSlice() == "modifiers funcKeyword name signature body semicolon ");

    SLANG_CHECK(getCSTClassInfo(CSTNodeClass::Declaration).isAbstract);
    SLANG_CHECK(
        isSameOrContainedClass(CSTNodeClass::FunctionDeclaration, CSTNodeClass::Declaration));
    SLANG_CHECK(isSameOrContainedClass(CSTNodeClass::Declaration, CSTNodeClass::Declaration));
    SLANG_CHECK(isSameOrContainedClass(CSTNodeClass::CatchClause, CSTNodeClass::Node));
    SLANG_CHECK(
        isSameOrContainedClass(CSTNodeClass::ExpressionForAction, CSTNodeClass::ForInitializer));
    SLANG_CHECK(
        !isSameOrContainedClass(CSTNodeClass::FunctionDeclaration, CSTNodeClass::Statement));
    SLANG_CHECK(
        !isSameOrContainedClass(CSTNodeClass::Declaration, CSTNodeClass::FunctionDeclaration));

    // Every class has a name, every concrete class has a description for diagnostics,
    // and the range of the classes that a class contains lies inside the enumeration.
    //
    const int classCount = int(CSTNodeClass::Count);
    bool doesEveryClassHaveName = true;
    bool doesEveryConcreteClassHaveDescription = true;
    bool isEveryRangeInsideEnumeration = true;
    for (int classIndex = 0; classIndex < classCount; ++classIndex)
    {
        const CSTClassInfo& classInfo = getCSTClassInfo(CSTNodeClass(classIndex));
        if (classInfo.name == nullptr || classInfo.name[0] == 0)
            doesEveryClassHaveName = false;
        if (!classInfo.isAbstract && classInfo.description == nullptr)
            doesEveryConcreteClassHaveDescription = false;
        if (classIndex + classInfo.containedClassCount >= classCount)
            isEveryRangeInsideEnumeration = false;
    }
    SLANG_CHECK(doesEveryClassHaveName);
    SLANG_CHECK(doesEveryConcreteClassHaveDescription);
    SLANG_CHECK(isEveryRangeInsideEnumeration);
    SLANG_CHECK(getCSTClassInfo(CSTNodeClass::Node).containedClassCount == classCount - 1);
}

// The test `cstNodesAnswerClassQueries` checks `is` and `as` on a node of a tree.
//
SLANG_UNIT_TEST(cstNodesAnswerClassQueries, NoRenderApi)
{
    const ParsedModule parsed(UnownedStringSlice::fromLiteral("func f();"));
    const CSTNode* node = parsed.getTree().root->declarations[0];
    SLANG_CHECK(node->nodeClass == CSTNodeClass::FunctionDeclaration);
    SLANG_CHECK(is<CSTNode>(node));
    SLANG_CHECK(is<CSTDeclaration>(node));
    SLANG_CHECK(is<CSTFunctionDeclaration>(node));
    SLANG_CHECK(!is<CSTVariableDeclaration>(node));
    SLANG_CHECK(!is<CSTStatement>(node));
    SLANG_CHECK(as<CSTFunctionDeclaration>(node) == node);
    SLANG_CHECK(as<CSTStatement>(node) == nullptr);
}

// The test `cstVisitFieldsVisitsEveryField` checks that `visitFields` visits each field
// of a node in the order of the table of node classes, whether or not the field holds
// anything.
//
SLANG_UNIT_TEST(cstVisitFieldsVisitsEveryField, NoRenderApi)
{
    const ParsedModule parsed(UnownedStringSlice::fromLiteral("import a.b; func f(x : int);"));
    const SyntaxTree& tree = parsed.getTree();

    FieldRecorder importRecorder;
    visitFields(tree.root->declarations[0], importRecorder);
    SLANG_CHECK(
        importRecorder.record.getUnownedSlice() ==
        "modifiers:List importKeyword:Token moduleReference:Child semicolon:Token");

    FieldRecorder functionRecorder;
    const CSTFunctionDeclaration* function = as<CSTFunctionDeclaration>(tree.root->declarations[1]);
    visitFields(function, functionRecorder);
    SLANG_CHECK(
        functionRecorder.record.getUnownedSlice() ==
        "modifiers:List funcKeyword:Token name:Token signature:Child body:Child semicolon:Token");

    FieldRecorder parametersRecorder;
    visitFields(function->signature->parameters, parametersRecorder);
    SLANG_CHECK(
        parametersRecorder.record.getUnownedSlice() ==
        "openParenthesis:Token parameters:SeparatedList closeParenthesis:Token");

    FieldRecorder nameRecorder;
    const CSTImportDeclaration* import = as<CSTImportDeclaration>(tree.root->declarations[0]);
    visitFields(import->moduleReference, nameRecorder);
    SLANG_CHECK(nameRecorder.record.getUnownedSlice() == "name:SeparatedTokens");
}

// The test `cstDumpFollowsItsOptions` checks the two options of the dump: one shows the
// tokens that a dump otherwise leaves out, and one puts each field on its own line.
//
SLANG_UNIT_TEST(cstDumpFollowsItsOptions, NoRenderApi)
{
    const UnownedStringSlice text = UnownedStringSlice::fromLiteral("func f(a : int, b : int);");

    CSTDumpOptions everyTokenOptions;
    everyTokenOptions.shouldShowEveryToken = true;
    checkEqual(
        dumpFirstDeclaration(text, everyTokenOptions),
        "(FunctionDeclaration funcKeyword:func name:f signature:(FunctionSignature "
        "parameters:(ParametersClause openParenthesis:( parameters:[(ParameterDeclaration name:a "
        "typeAscription:(TypeAscriptionClause colon:: type:(NameTerm name:int))) , "
        "(ParameterDeclaration name:b typeAscription:(TypeAscriptionClause colon:: type:(NameTerm "
        "name:int)))] closeParenthesis:))) semicolon:;)",
        "the dump with every token",
        __FILE__,
        __LINE__);

    CSTDumpOptions lineBreakOptions;
    lineBreakOptions.shouldBreakLines = true;
    checkEqual(
        dumpFirstDeclaration(UnownedStringSlice::fromLiteral("let x = 1;"), lineBreakOptions),
        "(VariableDeclaration\n"
        "  variableKeyword:let\n"
        "  name:x\n"
        "  initialValue:(InitialValueClause\n"
        "    value:(LiteralTerm\n"
        "      literal:1)))",
        "the dump with line breaks",
        __FILE__,
        __LINE__);
}

// The macro `SLANG_CHECK_PROBLEM_OF_TREE` checks that the problem that
// `verifySyntaxTree` finds in `tree` is `expected`, which is an empty string for a tree
// without a problem.
//
#define SLANG_CHECK_PROBLEM_OF_TREE(tree, expected) \
    checkEqual(findProblemOfTree(tree), expected, "the problem of the tree", __FILE__, __LINE__)

// The test `cstVerifierFindsBrokenTrees` checks that `verifySyntaxTree` finds the
// problem of a tree that lacks one of the properties that it checks, and describes
// that problem. Each case takes a tree of the parser, which has every property,
// changes one thing about it, and names the tokens by their indices in the token
// list. The test has no case for a token of the wrong lexeme kind or spelling, for a
// child of the wrong class, or for a wrong separator.
//
SLANG_UNIT_TEST(cstVerifierFindsBrokenTrees, NoRenderApi)
{
    // The tokens of `garbage; func f();` are `garbage` `;` `func` `f` `(` `)` `;` and
    // the end of the source unit. The parser skips the first two, and gives them to an
    // error declaration.
    //
    const UnownedStringSlice textWithSkippedTokens =
        UnownedStringSlice::fromLiteral("garbage; func f();");

    // Without its skipped range, the tree no longer covers its token list.
    //
    {
        const ParsedModule parsed(textWithSkippedTokens);
        SyntaxTree tree = parsed.getTree();
        SLANG_CHECK_PROBLEM_OF_TREE(tree, "");
        SLANG_CHECK(tree.skippedRanges.getCount() == 1);
        tree.skippedRanges.clear();
        SLANG_CHECK_PROBLEM_OF_TREE(
            tree,
            "token 0 is held by no field and lies in no skipped range");
    }

    // A skipped range that is one token too wide, or that lies over a token of a tree
    // without skipped tokens, covers a token that a field holds.
    //
    {
        const ParsedModule parsed(textWithSkippedTokens);
        SyntaxTree tree = parsed.getTree();
        tree.skippedRanges[0].lastToken += 1;
        SLANG_CHECK_PROBLEM_OF_TREE(
            tree,
            "the field funcKeyword of a node of the class FunctionDeclaration, with the tokens "
            "2 to 6, holds a token that lies in a skipped range");
    }
    {
        const ParsedModule parsed(UnownedStringSlice::fromLiteral("func f();"));
        SyntaxTree tree = parsed.getTree();
        SLANG_CHECK_PROBLEM_OF_TREE(tree, "");
        tree.skippedRanges.add(SkippedTokenRange{0, 0});
        SLANG_CHECK_PROBLEM_OF_TREE(
            tree,
            "the field funcKeyword of a node of the class FunctionDeclaration, with the tokens "
            "0 to 4, holds a token that lies in a skipped range");
    }

    // The skipped ranges are in the order of the tokens, do not touch one another, are
    // not empty, and lie inside the token list.
    //
    {
        const ParsedModule parsed(textWithSkippedTokens);
        SyntaxTree tree = parsed.getTree();
        tree.skippedRanges.add(SkippedTokenRange{1, 1});
        SLANG_CHECK_PROBLEM_OF_TREE(
            tree,
            "the skipped range from token 1 to token 1 overlaps or directly follows the range "
            "before it");
        tree.skippedRanges[1] = SkippedTokenRange{4, 3};
        SLANG_CHECK_PROBLEM_OF_TREE(tree, "the skipped range from token 4 to token 3 is empty");
        tree.skippedRanges[1] = SkippedTokenRange{7, 8};
        SLANG_CHECK_PROBLEM_OF_TREE(
            tree,
            "the skipped range from token 7 to token 8 is outside the token list");
    }

    // A node that has a skipped token among its tokens contains an error.
    //
    {
        const ParsedModule parsed(textWithSkippedTokens);
        const SyntaxTree& tree = parsed.getTree();
        removeFlag(tree.root->declarations[0], CSTNodeFlag::ContainsError);
        SLANG_CHECK_PROBLEM_OF_TREE(
            tree,
            "a node of the class ErrorDeclaration, with the tokens 0 to 1, has the skipped "
            "token 0 among its tokens, and does not have the flag ContainsError");
    }

    // The root holds every token of the token list.
    //
    {
        const ParsedModule parsed(UnownedStringSlice::fromLiteral("func f();"));
        const SyntaxTree& tree = parsed.getTree();
        const_cast<CSTSourceUnit*>(tree.root)->firstToken = 1;
        SLANG_CHECK_PROBLEM_OF_TREE(
            tree,
            "the root has the tokens 1 to 5, and the token list has the tokens 0 to 5");
    }

    // Each token that a field holds is one of the tokens of the node of the field.
    //
    {
        const ParsedModule parsed(UnownedStringSlice::fromLiteral("func f();"));
        const SyntaxTree& tree = parsed.getTree();
        getMutableNode(tree.root->declarations, 0)->lastToken -= 1;
        SLANG_CHECK_PROBLEM_OF_TREE(
            tree,
            "the field semicolon of a node of the class FunctionDeclaration, with the tokens 0 "
            "to 3, holds a token outside the tokens of its node");
    }

    // A node above a node that contains an error contains that error.
    //
    {
        const ParsedModule parsed(UnownedStringSlice::fromLiteral("func f"));
        const SyntaxTree& tree = parsed.getTree();
        SLANG_CHECK_PROBLEM_OF_TREE(tree, "");
        SLANG_CHECK(tree.root->hasFlag(CSTNodeFlag::ContainsError));
        removeFlag(tree.root, CSTNodeFlag::ContainsError);
        SLANG_CHECK_PROBLEM_OF_TREE(
            tree,
            "a node of the class FunctionDeclaration, with the tokens 0 to 1, has the flag "
            "ContainsError, and the node above it does not");
    }

    // A function declaration holds a body or a `;`. One that holds neither is the
    // result of a syntax error, so it contains an error.
    //
    {
        const ParsedModule parsed(UnownedStringSlice::fromLiteral("func f()"));
        const SyntaxTree& tree = parsed.getTree();
        SLANG_CHECK_PROBLEM_OF_TREE(tree, "");
        removeFlag(tree.root->declarations[0], CSTNodeFlag::ContainsError);
        SLANG_CHECK_PROBLEM_OF_TREE(
            tree,
            "a node of the class FunctionDeclaration, with the tokens 0 to 3, holds neither of "
            "the two fields of which a node of its class holds one, and does not have the "
            "flag ContainsError");
    }

    // A generic parameters clause holds at least one parameter. An empty one is the
    // result of a syntax error, so it contains an error.
    //
    {
        const ParsedModule parsed(UnownedStringSlice::fromLiteral("struct S<> { }"));
        const SyntaxTree& tree = parsed.getTree();
        SLANG_CHECK_PROBLEM_OF_TREE(tree, "");
        const CSTStructDeclaration* declaration =
            as<CSTStructDeclaration>(tree.root->declarations[0]);
        removeFlag(declaration->genericParameters, CSTNodeFlag::ContainsError);
        SLANG_CHECK_PROBLEM_OF_TREE(
            tree,
            "the field parameters of a node of the class GenericParametersClause, with the "
            "tokens 2 to 3, requires at least one node, and the node does not have the flag "
            "ContainsError");
    }

    // A missing node has the class of the field that holds it. The field `value` has
    // an abstract class, which no node has, so that field can hold no missing node.
    // The parser gives the field an error term for the term that `let x = ;` lacks,
    // and the case marks that error term as a missing node.
    //
    {
        const ParsedModule parsed(UnownedStringSlice::fromLiteral("let x = ;"));
        const SyntaxTree& tree = parsed.getTree();
        SLANG_CHECK_PROBLEM_OF_TREE(tree, "");
        const CSTVariableDeclaration* variable =
            as<CSTVariableDeclaration>(tree.root->declarations[0]);
        CSTTerm* value = const_cast<CSTTerm*>(variable->initialValue->value);
        SLANG_CHECK(value->nodeClass == CSTNodeClass::ErrorTerm);
        value->flags = CSTNodeFlags(value->flags | CSTNodeFlag::IsMissing);
        SLANG_CHECK_PROBLEM_OF_TREE(
            tree,
            "the field value of a node of the class InitialValueClause, with the tokens 2 to "
            "2, holds a missing node of a class other than the class of the field");
    }
}
