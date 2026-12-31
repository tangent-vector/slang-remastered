// slang-remastered-bodies.cpp
#include "slang-remastered/front-end/hir/slang-remastered-bodies.h"

//
// This file holds the table behind `getBodyNodeClassInfo`, which a text template
// generates from the schema `slang-remastered-body-defs.lua`, and the two walks over a
// body that the HIR itself provides: the dump and the verifier. `../front-end.md`
// describes text templates.
//

namespace SlangRemastered
{

namespace
{

// clang-format off
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/hir/slang-remastered-body-defs.lua")

/// The `BodyNodeClassInfo` of each class, at the index that is the value of the class.
///
const BodyNodeClassInfo kBodyNodeClassInfos[] = {
% for _, class in ipairs(schema.classes) do
    {"$(class.name)", $(class.isAbstract and "true" or "false"), $(class.containedClassCount)},
% end
};
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/hir/slang-remastered-bodies.cpp.fiddle"
#endif // FIDDLE END
// clang-format on

static_assert(SLANG_COUNT_OF(kBodyNodeClassInfos) == size_t(BodyNodeClass::Count));

/// The largest number of nodes beneath a node, for a class that sets no limit.
///
const Index kNoMaxCount = Index(0x7fffffff);

/// Is `node` an expression?
///
bool isExpr(const BodyNode* node)
{
    return isNodeOfClass(node, BodyNodeClass::Expr);
}

/// Is `node` an expression that can stand where a place is needed: a place, or the
/// expression that stands for something already reported?
///
bool isPlaceOrError(const BodyNode* node)
{
    return node->isPlace || node->nodeClass == BodyNodeClass::ErrorExpr;
}

} // namespace

const BodyNodeClassInfo& getBodyNodeClassInfo(BodyNodeClass nodeClass)
{
    SLANG_ASSERT(nodeClass < BodyNodeClass::Count);
    return kBodyNodeClassInfos[Index(nodeClass)];
}

bool isSameOrContainedClass(BodyNodeClass nodeClass, BodyNodeClass outerClass)
{
    // A class and the classes that it contains have consecutive values, which begin
    // with the value of the class.
    //
    const Index firstClass = Index(outerClass);
    const Index lastClass = firstClass + getBodyNodeClassInfo(outerClass).containedClassCount;
    return Index(nodeClass) >= firstClass && Index(nodeClass) <= lastClass;
}

void appendBodyNode(StringBuilder& builder, const BodyNode* node)
{
    // A value has a form of its own, which is short and has no parentheses around it,
    // so a body that names a variable or a constant stays readable.
    //
    if (node->nodeClass == BodyNodeClass::ValueExpr)
    {
        appendValue(builder, node->value);
        return;
    }

    builder << "(" << getBodyNodeClassInfo(node->nodeClass).name;

    // The parts that are no nodes come before the nodes beneath the node, apart from
    // the field of a `Member`, which follows the base as it does in the source text.
    //
    if (node->binding)
    {
        builder << " " << node->binding->name << ":";
        appendValue(builder, node->type);
    }
    for (const BodyNode* child : node->children)
    {
        builder << " ";
        appendBodyNode(builder, child);
    }
    if (node->nodeClass == BodyNodeClass::Member)
        builder << " " << getBindingOfPath(node->value)->name;
    builder << ")";
}

namespace
{

/// The walk that verifies the nodes of one body.
///
class BodyVerifier
{
public:
    explicit BodyVerifier(StringBuilder& outProblem)
        : m_outProblem(outProblem)
    {
    }

    /// Verify `node`, and then each node beneath it.
    ///
    bool verifyNode(const BodyNode* node)
    {
        if (node->nodeClass >= BodyNodeClass::Count ||
            getBodyNodeClassInfo(node->nodeClass).isAbstract)
        {
            m_outProblem << "a body node has no concrete class";
            return false;
        }
        if (!verifyPartsOfNode(node))
            return false;
        for (const BodyNode* child : node->children)
        {
            if (!child)
                return fail(node, "holds a null node");
            if (!verifyNode(child))
                return false;
        }
        return true;
    }

private:
    /// Verify the parts of `node` that its class gives it, without the nodes beneath
    /// it.
    ///
    bool verifyPartsOfNode(const BodyNode* node)
    {
        // Every expression has a type, and only an expression is a place.
        //
        if (isExpr(node) && !node->type)
            return fail(node, "is an expression without a type");
        if (!isExpr(node) && node->isPlace)
            return fail(node, "is a statement that is a place");

        const ConstArrayView<const BodyNode*> children = node->children;
        switch (node->nodeClass)
        {
        case BodyNodeClass::ValueExpr:
            if (!node->value)
                return fail(node, "has no value");
            return verifyChildren(node, 0, 0, 0);

        case BodyNodeClass::ThisExpr:
        case BodyNodeClass::ErrorExpr:
        case BodyNodeClass::ErrorStmt:
            return verifyChildren(node, 0, 0, 0);

        case BodyNodeClass::Read:
            if (!verifyChildren(node, 1, 1, 1))
                return false;
            if (!isPlaceOrError(children[0]))
                return fail(node, "reads something that is not a place");
            return true;

        case BodyNodeClass::Call:
            return verifyChildren(node, 1, kNoMaxCount, kNoMaxCount);

        case BodyNodeClass::Member:
            if (!node->value || !isValueOfClass(node->value, ValueClass::Path))
                return fail(node, "has no reference to a field");
            if (!verifyChildren(node, 1, 1, 1))
                return false;
            if (node->isPlace && !isPlaceOrError(children[0]))
                return fail(node, "is a place whose base is not a place");
            return true;

        case BodyNodeClass::MakeTuple:
            return verifyChildren(node, 0, kNoMaxCount, kNoMaxCount);

        case BodyNodeClass::LocalLet:
        case BodyNodeClass::LocalVar:
            if (!node->binding || !node->type)
                return fail(node, "has no binding or no type");
            return verifyChildren(node, 0, 1, 1);

        case BodyNodeClass::Write:
            if (!verifyChildren(node, 2, 2, 2))
                return false;
            if (!isPlaceOrError(children[0]))
                return fail(node, "writes to something that is not a place");
            return true;

        case BodyNodeClass::ExprStmt:
            return verifyChildren(node, 1, 1, 1);

        case BodyNodeClass::BlockStmt:
            return verifyChildren(node, 0, kNoMaxCount, 0);

        // The condition is an expression, and each branch is a statement.
        //
        case BodyNodeClass::If:
            return verifyChildren(node, 2, 3, 1);

        case BodyNodeClass::While:
            return verifyChildren(node, 2, 2, 1);

        case BodyNodeClass::Return:
            return verifyChildren(node, 0, 1, 1);

        case BodyNodeClass::Break:
        case BodyNodeClass::Continue:
            if (!node->target || node->target->nodeClass != BodyNodeClass::While)
                return fail(node, "names no loop");
            return verifyChildren(node, 0, 0, 0);

        default:
            break;
        }
        SLANG_UNREACHABLE("a concrete node class that the verifier does not know");
    }

    /// Verify that `node` has at least `minCount` and at most `maxCount` nodes beneath
    /// it, of which the first `exprCount` are expressions and the rest are statements.
    ///
    bool verifyChildren(const BodyNode* node, Index minCount, Index maxCount, Index exprCount)
    {
        const ConstArrayView<const BodyNode*> children = node->children;
        if (children.getCount() < minCount || children.getCount() > maxCount)
            return fail(node, "has the wrong number of nodes beneath it");
        for (Index i = 0; i < children.getCount(); i++)
        {
            if (!children[i])
                return fail(node, "holds a null node");
            if (isExpr(children[i]) != (i < exprCount))
                return fail(node, "holds a statement in place of an expression, or the reverse");
        }
        return true;
    }

    /// Describe the problem `problem` with `node`, and return `false`.
    ///
    bool fail(const BodyNode* node, const char* problem)
    {
        m_outProblem << "a body node of the class " << getBodyNodeClassInfo(node->nodeClass).name
                     << " " << problem;
        return false;
    }

    StringBuilder& m_outProblem;
};

} // namespace

bool verifyBodyNode(const BodyNode* node, StringBuilder& outProblem)
{
    BodyVerifier verifier(outProblem);
    return verifier.verifyNode(node);
}

} // namespace SlangRemastered
