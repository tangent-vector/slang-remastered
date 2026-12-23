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

/// Records each field that `visitFields` visits, as the name of the field, a colon, and
/// the kind of the function that visited it, with a space between two fields.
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

/// Does `tree` have every property that `verifySyntaxTree` checks?
///
bool isTreeSound(const SyntaxTree& tree)
{
    StringBuilder problem;
    return verifySyntaxTree(tree, problem);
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
// about a class, and that the classes that a class contains are a range that begins
// with the class.
//
SLANG_UNIT_TEST(cstClassTableDescribesClasses, NoRenderApi)
{
    const CSTClassInfo& functionClass = getCSTClassInfo(CSTNodeClass::FunctionDeclaration);
    SLANG_CHECK(UnownedStringSlice(functionClass.name) == "FunctionDeclaration");
    SLANG_CHECK(!functionClass.isAbstract);
    SLANG_CHECK(functionClass.containedClassCount == 0);
    SLANG_CHECK(functionClass.structSize == sizeof(CSTFunctionDeclaration));

    // The fields of a class are those of the classes that contain it, and then its
    // own, in the order of the schema.
    //
    StringBuilder fieldNames;
    for (const CSTFieldInfo& field : functionClass.getFields())
        fieldNames << field.name << " ";
    SLANG_CHECK(
        fieldNames.getUnownedSlice() == "modifiers funcKeyword name signature body semicolon ");

    SLANG_CHECK(getCSTClassInfo(CSTNodeClass::Declaration).isAbstract);
    SLANG_CHECK(doesClassContain(CSTNodeClass::Declaration, CSTNodeClass::FunctionDeclaration));
    SLANG_CHECK(doesClassContain(CSTNodeClass::Declaration, CSTNodeClass::Declaration));
    SLANG_CHECK(doesClassContain(CSTNodeClass::Node, CSTNodeClass::CatchClause));
    SLANG_CHECK(doesClassContain(CSTNodeClass::ForInitializer, CSTNodeClass::ExpressionForAction));
    SLANG_CHECK(!doesClassContain(CSTNodeClass::Statement, CSTNodeClass::FunctionDeclaration));
    SLANG_CHECK(!doesClassContain(CSTNodeClass::FunctionDeclaration, CSTNodeClass::Declaration));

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
        "modifiers:List importKeyword:Token module:Child semicolon:Token");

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
    visitFields(import->module, nameRecorder);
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

// The test `cstVerifierFindsBrokenTrees` checks that `verifySyntaxTree` rejects a tree
// that lacks one of the properties that it checks. Each case takes a tree of the
// parser, which has them all, and changes one thing about it.
//
SLANG_UNIT_TEST(cstVerifierFindsBrokenTrees, NoRenderApi)
{
    // A tree with skipped tokens no longer covers its token list without its skipped
    // ranges.
    //
    {
        const ParsedModule parsed(UnownedStringSlice::fromLiteral("garbage; func f();"));
        SyntaxTree tree = parsed.getTree();
        SLANG_CHECK(isTreeSound(tree));
        SLANG_CHECK(tree.skippedRanges.getCount() == 1);
        tree.skippedRanges.clear();
        SLANG_CHECK(!isTreeSound(tree));
    }

    // A skipped range over a token that a node holds makes two holders of that token.
    //
    {
        const ParsedModule parsed(UnownedStringSlice::fromLiteral("func f();"));
        SyntaxTree tree = parsed.getTree();
        SLANG_CHECK(isTreeSound(tree));
        tree.skippedRanges.add(SkippedTokenRange{0, 0});
        SLANG_CHECK(!isTreeSound(tree));
    }

    // The nodes of a tree are constant, so the two cases below cast that away to break
    // a node. A node whose range ends before its last token does not hold that token,
    // and a node that contains an error has the flag that says so.
    //
    {
        const ParsedModule parsed(UnownedStringSlice::fromLiteral("func f();"));
        const SyntaxTree& tree = parsed.getTree();
        CSTNode* declaration = const_cast<CSTNode*>(tree.root->declarations.asNodes()[0]);
        declaration->lastToken -= 1;
        SLANG_CHECK(!isTreeSound(tree));
    }
    {
        const ParsedModule parsed(UnownedStringSlice::fromLiteral("func f"));
        const SyntaxTree& tree = parsed.getTree();
        SLANG_CHECK(isTreeSound(tree));
        CSTSourceUnit* root = const_cast<CSTSourceUnit*>(tree.root);
        SLANG_CHECK(root->hasFlag(CSTNodeFlag::ContainsError));
        root->flags = CSTNodeFlags(root->flags & ~CSTNodeFlag::ContainsError);
        SLANG_CHECK(!isTreeSound(tree));
    }
}
