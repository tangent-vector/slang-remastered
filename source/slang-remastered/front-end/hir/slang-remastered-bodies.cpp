// slang-remastered-bodies.cpp
#include "slang-remastered/front-end/hir/slang-remastered-bodies.h"

#include "slang-remastered/front-end/hir/slang-remastered-class-hierarchy.h"
#include "slang-remastered/front-end/hir/slang-remastered-decls.h"
#include "slang-remastered/front-end/hir/slang-remastered-value-refs.h"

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
    {
        .name = "$(class.name)",
        .isAbstract = $(class.isAbstract and "true" or "false"),
        .containedClassCount = $(class.containedClassCount),
    },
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

/// The number of expressions among the nodes beneath a node, for a class whose nodes
/// beneath it are all expressions.
///
const Index kEveryChildIsExpr = Index(0x7fffffff);

/// What the class of a node requires of the nodes beneath the node.
///
struct ShapeOfChildren
{
    /// The smallest and the largest number of nodes beneath the node.
    ///
    Index minCount;
    Index maxCount;

    /// The number of nodes at the start of the list that are expressions. Every node
    /// after them is a statement.
    ///
    Index exprCount;
};

/// Is `node` an expression?
///
bool isExpr(const BodyNode* node)
{
    return isNodeOfClass(node, BodyNodeClass::Expr);
}

/// Is `node` a statement?
///
bool isStmt(const BodyNode* node)
{
    return isNodeOfClass(node, BodyNodeClass::Stmt);
}

/// Is `node` a statement that a `Break` can leave: a loop, or a `Switch`?
///
bool isLoopOrSwitch(const BodyNode* node)
{
    return isNodeOfClass(node, BodyNodeClass::Loop) || node->nodeClass == BodyNodeClass::Switch;
}

/// Is `node` an expression that can stand where a place is needed: a place, or the
/// expression that stands for something already reported?
///
bool isPlaceOrError(const BodyNode* node)
{
    return node->isPlace || node->nodeClass == BodyNodeClass::ErrorExpr;
}

/// Does `value` refer to a variable: is it a reference to a declaration whose leaf
/// content is a local variable, or of a class of variables?
///
bool doesValueReferToVariable(const Value* value)
{
    if (!isValueOfClass(value, ValueClass::Path))
        return false;
    return isContentClassOfVariable(getLeafContent(getBindingOfPath(value))->contentClass);
}

/// Can an expression of the type `actualType` stand where the type `neededType` is
/// needed?
///
/// The two types are the same, unless one of them has an error: the checker has
/// reported such a type, and does not compare it with another.
///
bool doesTypeFit(const Value* actualType, const Value* neededType)
{
    if (actualType == neededType)
        return true;
    return doesValueHaveError(actualType) || doesValueHaveError(neededType);
}

/// Is `node` a `Call` of a function that throws?
///
/// `node` need not have been verified.
///
bool isCallOfThrowingFunction(const BodyNode* node)
{
    if (node->nodeClass != BodyNodeClass::Call)
        return false;
    if (node->children.getCount() == 0)
        return false;
    const BodyNode* callee = node->children[0];
    if (!callee || !callee->classifier)
        return false;
    if (!isValueOfClass(callee->classifier, ValueClass::FuncType))
        return false;
    return getErrorTypeOfFuncType(callee->classifier) != nullptr;
}

/// Does a `CatchClause` of `doCatch`, a `DoCatch` whose parts have been verified, take
/// a thrown error of the type `typeOfThrownError`?
///
bool doesDoCatchTakeThrownError(const BodyNode* doCatch, const Value* typeOfThrownError)
{
    for (Index i = 1; i < doCatch->children.getCount(); i++)
    {
        // A clause without a type takes the thrown errors of every type. The type of
        // a clause that the checker has reported can have an error, and such a type
        // stands in for any type.
        //
        const Value* typeOfClause = doCatch->children[i]->classifier;
        if (!typeOfClause)
            return true;
        if (doesTypeFit(typeOfThrownError, typeOfClause))
            return true;
    }
    return false;
}

} // namespace

const BodyNodeClassInfo& getBodyNodeClassInfo(BodyNodeClass nodeClass)
{
    SLANG_ASSERT(nodeClass < BodyNodeClass::Count);
    return kBodyNodeClassInfos[Index(nodeClass)];
}

bool isSameOrContainedClass(BodyNodeClass nodeClass, BodyNodeClass outerClass)
{
    return isIndexOfSameOrContainedClass(
        Index(nodeClass),
        Index(outerClass),
        getBodyNodeClassInfo(outerClass).containedClassCount);
}

bool isConstantExpr(const BodyNode* node)
{
    if (node->nodeClass != BodyNodeClass::ValueExpr || node->isPlace)
        return false;

    // A value that is no path is a constant of the value table, such as an
    // `IntValue`. Of the paths that a `ValueExpr` holds, only one to an enum case
    // denotes a constant.
    //
    const Value* value = node->value;
    if (!isValueOfClass(value, ValueClass::Path))
        return true;
    return EnumCaseDeclContent::contains(value);
}

namespace
{

/// Append to `builder` the part of the jump `jump` that says which statement is its
/// target, when that statement is not the innermost one that a jump of its class can
/// leave or continue.
/// `loopsAndSwitchesAround` holds the loops and the `Switch` statements around the
/// jump, from the outermost.
///
void appendTargetOfJump(
    StringBuilder& builder,
    const BodyNode* jump,
    const List<const BodyNode*>& loopsAndSwitchesAround)
{
    // The verifier reports a jump whose target is no statement around it, and the dump
    // of such a jump says that it found none.
    //
    const Index indexOfTarget = loopsAndSwitchesAround.lastIndexOf(jump->target);
    if (indexOfTarget < 0)
    {
        builder << " outer:?";
        return;
    }

    // The number that we write is the number of statements that stand around the jump
    // inside its target, and that a jump of its class can leave or continue too: a
    // `Continue` cannot continue a `Switch`, so it does not count one.
    //
    const bool isContinue = jump->nodeClass == BodyNodeClass::Continue;
    Index countOfTargetsInside = 0;
    for (Index i = indexOfTarget + 1; i < loopsAndSwitchesAround.getCount(); i++)
    {
        if (isContinue && !isNodeOfClass(loopsAndSwitchesAround[i], BodyNodeClass::Loop))
            continue;
        countOfTargetsInside++;
    }
    if (countOfTargetsInside != 0)
        builder << " outer:" << countOfTargetsInside;
}

/// Append `node` to `builder` as `appendBodyNode` does, as a node that stands inside
/// the loops and the `Switch` statements `loopsAndSwitchesAround`, which the list holds
/// from the outermost.
///
void appendBodyNodeInsideLoopsAndSwitches(
    StringBuilder& builder,
    const BodyNode* node,
    List<const BodyNode*>& loopsAndSwitchesAround)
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
        appendValue(builder, node->classifier);
    }
    if (isNodeOfClass(node, BodyNodeClass::Break) || isNodeOfClass(node, BodyNodeClass::Continue))
        appendTargetOfJump(builder, node, loopsAndSwitchesAround);

    // A loop or a `Switch` is around each node beneath it.
    //
    const bool isTargetOfJumps = isLoopOrSwitch(node);
    if (isTargetOfJumps)
        loopsAndSwitchesAround.add(node);
    for (const BodyNode* child : node->children)
    {
        builder << " ";
        appendBodyNodeInsideLoopsAndSwitches(builder, child, loopsAndSwitchesAround);
    }
    if (isTargetOfJumps)
        loopsAndSwitchesAround.removeLast();

    if (node->nodeClass == BodyNodeClass::Member)
        builder << " " << getBindingOfPath(node->value)->name;
    builder << ")";
}

} // namespace

void appendBodyNode(StringBuilder& builder, const BodyNode* node)
{
    List<const BodyNode*> loopsAndSwitchesAround;
    appendBodyNodeInsideLoopsAndSwitches(builder, node, loopsAndSwitchesAround);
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
        if (node->nodeClass == BodyNodeClass::Defer)
            return verifyDeferredStatement(node->children[0]);
        if (node->nodeClass == BodyNodeClass::DoCatch)
            return verifyNodesBeneathDoCatch(node);

        // A jump names a loop or a `Switch` that is around it, so the walk keeps those
        // statements around the node that it is at. `verifyPartsOfNode` has shown that
        // no node beneath `node` is null.
        //
        const bool isTargetOfJumps = isLoopOrSwitch(node);
        if (isTargetOfJumps)
            m_loopsAndSwitchesAround.add(node);
        for (const BodyNode* child : node->children)
        {
            if (!verifyNode(child))
                return false;
        }
        if (isTargetOfJumps)
            m_loopsAndSwitchesAround.removeLast();

        // What the cases of a `Switch` must have between them can be told only once
        // each case has the parts of a case.
        //
        if (node->nodeClass == BodyNodeClass::Switch)
            return verifyCasesOfSwitch(node);
        return true;
    }

private:
    /// Verify `statement`, the deferred statement of a `Defer`, and then each node
    /// beneath it.
    ///
    bool verifyDeferredStatement(const BodyNode* statement)
    {
        // The program runs a deferred statement while control is leaving a scope, and
        // control then goes on as it was going. Control therefore cannot jump or
        // return out of a deferred statement: the target of a jump in it is a
        // statement beneath the `Defer`, and no `Return` stands in it. A thrown error
        // cannot leave a deferred statement either: only a `DoCatch` beneath the
        // `Defer` can take it. We therefore record how many of the statements of each
        // of our two lists stand around the `Defer`. While the walk is beneath the
        // `Defer`, no jump can have one of those loops and `Switch` statements as its
        // target, and no thrown error can go to a clause of one of those `DoCatch`
        // statements.
        //
        const InnermostDefer outerDefer = m_innermostDefer;
        m_innermostDefer.exists = true;
        m_innermostDefer.countOfLoopsAndSwitchesAround = m_loopsAndSwitchesAround.getCount();
        m_innermostDefer.countOfDoCatchesAround = m_doCatchesAround.getCount();
        const bool isStatementValid = verifyNode(statement);
        m_innermostDefer = outerDefer;
        return isStatementValid;
    }

    /// Verify each node beneath `doCatch`, a `DoCatch` whose parts have been verified.
    ///
    bool verifyNodesBeneathDoCatch(const BodyNode* doCatch)
    {
        // The clauses take the thrown errors of the first statement alone, so
        // `m_doCatchesAround` holds the `DoCatch` only while the walk is beneath that
        // statement.
        //
        m_doCatchesAround.add(doCatch);
        const bool isFirstStatementValid = verifyNode(doCatch->children[0]);
        m_doCatchesAround.removeLast();
        if (!isFirstStatementValid)
            return false;

        for (Index i = 1; i < doCatch->children.getCount(); i++)
        {
            if (!verifyNode(doCatch->children[i]))
                return false;
        }
        return true;
    }

    /// Verify that a thrown error of the type `typeOfThrownError`, which `node` gives
    /// rise to, does not leave the innermost `Defer` around `node`, when there is one.
    ///
    /// A thrown error whose type has an error is not held to that rule.
    ///
    bool verifyThrownErrorStaysBeneathDefer(const BodyNode* node, const Value* typeOfThrownError)
    {
        if (!m_innermostDefer.exists)
            return true;

        // The checker has reported a type that has an error, and it does not decide
        // where a thrown error of such a type goes.
        //
        if (doesValueHaveError(typeOfThrownError))
            return true;

        // A thrown error leaves a `Defer` unless a `DoCatch` beneath the `Defer` takes
        // it, as a jump leaves a `Defer` unless its target stands beneath the `Defer`.
        //
        const Index countAroundDefer = m_innermostDefer.countOfDoCatchesAround;
        for (Index i = m_doCatchesAround.getCount() - 1; i >= countAroundDefer; i--)
        {
            if (doesDoCatchTakeThrownError(m_doCatchesAround[i], typeOfThrownError))
                return true;
        }
        return fail(node, "gives rise to a thrown error that leaves a `Defer`");
    }

    /// Can a jump at the node that the walk is at have `target` as its target: is
    /// `target` a loop or a `Switch` around that node, and beneath the innermost
    /// `Defer` around that node, when there is one?
    ///
    bool canJumpHaveTarget(const BodyNode* target)
    {
        const Index indexOfTarget = m_loopsAndSwitchesAround.lastIndexOf(target);
        if (indexOfTarget < 0)
            return false;
        return indexOfTarget >= m_innermostDefer.countOfLoopsAndSwitchesAround;
    }

    /// Verify the parts of `node` that its class gives it, without verifying the nodes
    /// beneath it in turn.
    ///
    bool verifyPartsOfNode(const BodyNode* node)
    {
        // Every expression has a type, and only an expression is a place.
        //
        if (isExpr(node))
        {
            if (!node->classifier)
                return fail(node, "is an expression without a type");

            // An expression of a body computes a value when the program runs, or
            // denotes a place that holds one, so its type is a proper type, or the
            // error value. The checker also makes an expression for a term that denotes
            // a type, an interface, a module or a generic declaration, whose classifier
            // is no proper type, and it keeps no such expression in a body.
            //
            if (!ProperType::contains(node->classifier))
                return fail(node, "is an expression whose type is no proper type");
        }
        else if (node->isPlace)
        {
            return fail(node, "is no expression and is a place");
        }

        // Only a place allows an access, and every place allows reading. The checker
        // relies on both: it takes a term that allows no access for a term that denotes
        // no place, and it reads every place that the code uses as a value.
        //
        if (node->isPlace)
        {
            if ((node->accesses & Access::Read) == 0)
                return fail(node, "is a place that does not allow reading");
        }
        else if (node->accesses != 0)
        {
            return fail(node, "is no place and allows an access");
        }

        // A `Try` marks each call that can end with a thrown error, so the node that
        // holds a call of a function that throws is a `Try`.
        //
        const ConstArrayView<const BodyNode*> children = node->children;
        if (node->nodeClass != BodyNodeClass::Try)
        {
            for (const BodyNode* child : children)
            {
                if (child && isCallOfThrowingFunction(child))
                    return fail(node, "holds a call of a function that throws, and is no `Try`");
            }
        }

        switch (node->nodeClass)
        {
        case BodyNodeClass::ValueExpr:
            if (!node->value)
                return fail(node, "has no value");
            if (node->isPlace != doesValueReferToVariable(node->value))
                return fail(node, "is a place and refers to no variable, or the reverse");
            return verifyChildren(node, {.minCount = 0, .maxCount = 0, .exprCount = 0});

        case BodyNodeClass::ThisExpr:
            if (!node->isPlace)
                return fail(node, "is not a place");
            return verifyChildren(node, {.minCount = 0, .maxCount = 0, .exprCount = 0});

        case BodyNodeClass::ErrorExpr:
            if (!isErrorValue(node->classifier))
                return fail(node, "has a type that is not the error value");
            if (node->isPlace)
                return fail(node, "is a place");
            return verifyChildren(node, {.minCount = 0, .maxCount = 0, .exprCount = 0});

        case BodyNodeClass::ErrorStmt:
            return verifyChildren(node, {.minCount = 0, .maxCount = 0, .exprCount = 0});

        case BodyNodeClass::Read:
            if (!verifyChildren(node, {.minCount = 1, .maxCount = 1, .exprCount = 1}))
                return false;
            if (!isPlaceOrError(children[0]))
                return fail(node, "reads something that is not a place");
            if (node->isPlace)
                return fail(node, "is a place");
            if (node->classifier != children[0]->classifier)
                return fail(node, "has a type that is not the type of its place");
            return true;

        case BodyNodeClass::Call:
            return verifyCall(node);

        case BodyNodeClass::DefaultValue:
            if (!node->binding)
                return fail(node, "names no parameter");
            if (getLeafContent(node->binding)->contentClass != DeclContentClass::Param)
                return fail(node, "names no parameter");
            if (node->isPlace)
                return fail(node, "is a place");
            return verifyChildren(node, {.minCount = 0, .maxCount = 0, .exprCount = 0});

        case BodyNodeClass::Member:
            if (!node->value || !isValueOfClass(node->value, ValueClass::Path))
                return fail(node, "has no reference to a field");
            if (getLeafContent(getBindingOfPath(node->value))->contentClass !=
                DeclContentClass::Field)
                return fail(node, "has no reference to a field");
            if (!verifyChildren(node, {.minCount = 1, .maxCount = 1, .exprCount = 1}))
                return false;
            if (node->isPlace && !isPlaceOrError(children[0]))
                return fail(node, "is a place whose base is not a place");
            return true;

        case BodyNodeClass::Element:
            return verifyElement(node);

        case BodyNodeClass::BufferElement:
            return verifyBufferElement(node);

        case BodyNodeClass::ParameterGroupElement:
            return verifyParameterGroupElement(node);

        case BodyNodeClass::Swizzle:
            return verifySwizzle(node);

        case BodyNodeClass::MakeTuple:
            if (!verifyChildren(
                    node,
                    {.minCount = 0, .maxCount = kNoMaxCount, .exprCount = kEveryChildIsExpr}))
                return false;
            if (node->isPlace)
                return fail(node, "is a place");
            return verifyTypeOfTuple(node);

        case BodyNodeClass::MakeArray:
            return verifyMakeArray(node);
        case BodyNodeClass::MakeVector:
            return verifyMakeVector(node);
        case BodyNodeClass::MakeVectorFromScalar:
            return verifyMakeVectorFromScalar(node);

        case BodyNodeClass::Conditional:
            return verifyConditional(node);

        case BodyNodeClass::LocalLet:
        case BodyNodeClass::LocalVar:
            if (!node->binding || !node->classifier)
                return fail(node, "has no binding or no type");
            if (node->binding->content->contentClass != DeclContentClass::LocalBinding)
                return fail(node, "has a binding that is not the binding of a local variable");
            if (!verifyChildren(node, {.minCount = 0, .maxCount = 1, .exprCount = 1}))
                return false;
            if (children.getCount() == 1 && !doesTypeFit(children[0]->classifier, node->classifier))
                return fail(
                    node,
                    "has an initial value whose type is not the type of the variable");
            return true;

        case BodyNodeClass::Write:
            if (!verifyChildren(node, {.minCount = 2, .maxCount = 2, .exprCount = 2}))
                return false;
            if (!isPlaceOrError(children[0]))
                return fail(node, "writes to something that is not a place");
            if (!doesTypeFit(children[1]->classifier, children[0]->classifier))
                return fail(node, "writes a value whose type is not the type of the place");
            return true;

        case BodyNodeClass::ExprStmt:
            return verifyChildren(node, {.minCount = 1, .maxCount = 1, .exprCount = 1});

        case BodyNodeClass::BlockStmt:
            return verifyChildren(node, {.minCount = 0, .maxCount = kNoMaxCount, .exprCount = 0});

        // The condition is an expression, and each branch is a statement.
        //
        case BodyNodeClass::If:
            return verifyChildren(node, {.minCount = 2, .maxCount = 3, .exprCount = 1});

        // A loop has a condition, and then the statement that it repeats.
        //
        case BodyNodeClass::While:
        case BodyNodeClass::DoWhile:
            return verifyChildren(node, {.minCount = 2, .maxCount = 2, .exprCount = 1});

        // A `For` can have a third node beneath it: its step, which is the statement
        // that it runs after each run of the statement that it repeats.
        //
        case BodyNodeClass::For:
            return verifyChildren(node, {.minCount = 2, .maxCount = 3, .exprCount = 1});

        case BodyNodeClass::ForIn:
            return verifyForIn(node);

        case BodyNodeClass::Switch:
            return verifyPartsOfSwitch(node);

        case BodyNodeClass::SwitchCase:
            return verifyPartsOfSwitchCase(node);

        case BodyNodeClass::Return:
            if (m_innermostDefer.exists)
                return fail(node, "stands beneath a `Defer`");
            return verifyChildren(node, {.minCount = 0, .maxCount = 1, .exprCount = 1});

        // A `Break` leaves a loop or a `Switch`, and a `Continue` continues a loop.
        //
        case BodyNodeClass::Break:
            if (!canJumpHaveTarget(node->target))
                return fail(node, "names no loop or `Switch` that it can leave");
            return verifyChildren(node, {.minCount = 0, .maxCount = 0, .exprCount = 0});

        case BodyNodeClass::Continue:
            if (!canJumpHaveTarget(node->target))
                return fail(node, "names no loop that it can continue");
            if (!isNodeOfClass(node->target, BodyNodeClass::Loop))
                return fail(node, "names a statement that is no loop");
            return verifyChildren(node, {.minCount = 0, .maxCount = 0, .exprCount = 0});

        case BodyNodeClass::Discard:
            return verifyChildren(node, {.minCount = 0, .maxCount = 0, .exprCount = 0});

        // A `Defer` holds its deferred statement.
        //
        case BodyNodeClass::Defer:
            return verifyChildren(node, {.minCount = 1, .maxCount = 1, .exprCount = 0});

        case BodyNodeClass::Try:
            return verifyTry(node);

        // A `Throw` holds the expression of the thrown error, which is a value.
        //
        case BodyNodeClass::Throw:
            if (!verifyChildren(node, {.minCount = 1, .maxCount = 1, .exprCount = 1}))
                return false;
            if (children[0]->isPlace)
                return fail(node, "throws something that is no value");
            return verifyThrownErrorStaysBeneathDefer(node, children[0]->classifier);

        case BodyNodeClass::DoCatch:
            return verifyPartsOfDoCatch(node);

        case BodyNodeClass::CatchClause:
            return verifyPartsOfCatchClause(node);

        default:
            break;
        }
        SLANG_UNREACHABLE("a concrete node class that the verifier does not know");
    }

    /// Verify the parts of `node`, a `Switch`: a subject, which is a value, and then
    /// its cases.
    ///
    bool verifyPartsOfSwitch(const BodyNode* node)
    {
        if (!verifyCountOfChildren(node, 1, kNoMaxCount))
            return false;
        const ConstArrayView<const BodyNode*> children = node->children;
        if (!isExpr(children[0]) || children[0]->isPlace)
            return fail(node, "has a subject that is no value");
        for (Index i = 1; i < children.getCount(); i++)
        {
            if (children[i]->nodeClass != BodyNodeClass::SwitchCase)
                return fail(node, "holds a node that is no case after its subject");
        }
        return true;
    }

    /// Verify the parts of `node`, a `SwitchCase`: the values of the case, each of
    /// which is a constant, or an `ErrorExpr` for a value that the checker has
    /// reported, and then the block of its statements.
    ///
    bool verifyPartsOfSwitchCase(const BodyNode* node)
    {
        if (!verifyCountOfChildren(node, 1, kNoMaxCount))
            return false;
        const ConstArrayView<const BodyNode*> children = node->children;
        const Index valueCount = children.getCount() - 1;
        for (Index i = 0; i < valueCount; i++)
        {
            if (children[i]->nodeClass == BodyNodeClass::ErrorExpr)
                continue;
            if (!isConstantExpr(children[i]))
                return fail(node, "has a value that is no constant");
        }
        if (children[valueCount]->nodeClass != BodyNodeClass::BlockStmt)
            return fail(node, "does not end with the block of its statements");
        return true;
    }

    /// Verify what the cases of `node`, a `Switch`, must have between them: values of
    /// the type of the subject, no value twice, and at most one case without a value.
    /// Each case must have the parts of a case.
    ///
    bool verifyCasesOfSwitch(const BodyNode* node)
    {
        const ConstArrayView<const BodyNode*> children = node->children;
        const Value* typeOfSubject = children[0]->classifier;
        bool hasCaseWithoutValue = false;
        List<const Value*> values;
        for (Index i = 1; i < children.getCount(); i++)
        {
            const ConstArrayView<const BodyNode*> partsOfCase = children[i]->children;
            const Index valueCount = partsOfCase.getCount() - 1;
            if (valueCount == 0)
            {
                if (hasCaseWithoutValue)
                    return fail(node, "has two cases without a value");
                hasCaseWithoutValue = true;
            }
            for (Index j = 0; j < valueCount; j++)
            {
                // The value table holds one object for each value, so two cases state
                // the same constant exactly when their constants are the same object.
                //
                const BodyNode* valueNode = partsOfCase[j];
                if (valueNode->nodeClass == BodyNodeClass::ErrorExpr)
                    continue;
                if (!doesTypeFit(valueNode->classifier, typeOfSubject))
                    return fail(node, "has a case value whose type is not the type of its subject");
                if (values.contains(valueNode->value))
                    return fail(node, "has one value in two cases");
                values.add(valueNode->value);
            }
        }
        return true;
    }

    /// Verify the parts of `node`, a `Try`: a call of a function that throws, whose
    /// value is the value of the node.
    ///
    bool verifyTry(const BodyNode* node)
    {
        if (!verifyChildren(node, {.minCount = 1, .maxCount = 1, .exprCount = 1}))
            return false;
        const BodyNode* call = node->children[0];
        if (!isCallOfThrowingFunction(call))
            return fail(node, "holds no call of a function that throws");
        if (node->isPlace)
            return fail(node, "is a place");
        if (node->classifier != call->classifier)
            return fail(node, "has a type that is not the type of its call");
        const Value* typeOfThrownError = getErrorTypeOfFuncType(call->children[0]->classifier);
        return verifyThrownErrorStaysBeneathDefer(node, typeOfThrownError);
    }

    /// Verify the parts of `node`, a `DoCatch`: a statement, and then at least one
    /// `CatchClause`.
    ///
    bool verifyPartsOfDoCatch(const BodyNode* node)
    {
        if (!verifyCountOfChildren(node, 2, kNoMaxCount))
            return false;
        const ConstArrayView<const BodyNode*> children = node->children;
        if (!isStmt(children[0]))
            return fail(node, "has no statement before its clauses");
        for (Index i = 1; i < children.getCount(); i++)
        {
            if (children[i]->nodeClass != BodyNodeClass::CatchClause)
                return fail(node, "holds a node that is no `CatchClause` after its statement");
        }
        return true;
    }

    /// Verify the parts of `node`, a `CatchClause`: a statement, and either both a type
    /// and a local variable for the thrown errors that the clause takes, or neither.
    ///
    bool verifyPartsOfCatchClause(const BodyNode* node)
    {
        if (!verifyChildren(node, {.minCount = 1, .maxCount = 1, .exprCount = 0}))
            return false;
        if ((node->binding != nullptr) != (node->classifier != nullptr))
            return fail(node, "has a variable without a type, or the reverse");
        if (!node->binding)
            return true;
        if (node->binding->content->contentClass != DeclContentClass::LocalBinding)
            return fail(node, "has a binding that is not the binding of a local variable");
        return true;
    }

    /// Verify the parts of `node`, a `ForIn`: a sequence that is the value of an
    /// array, the statement to repeat, and a local variable of the element type of
    /// the array.
    ///
    /// As `verifyElement` does, the function checks that the type of the sequence
    /// has the form of an array type, and not which struct that type refers to.
    ///
    bool verifyForIn(const BodyNode* node)
    {
        if (!verifyChildren(node, {.minCount = 2, .maxCount = 2, .exprCount = 1}))
            return false;
        if (!node->binding || !node->classifier)
            return fail(node, "has no binding or no type");
        if (node->binding->content->contentClass != DeclContentClass::LocalBinding)
            return fail(node, "has a binding that is not the binding of a local variable");

        // The loop computes its sequence once, as a value. The checker makes no
        // `ForIn` of a sequence that has an error.
        //
        const BodyNode* sequence = node->children[0];
        if (sequence->isPlace)
            return fail(node, "has a place where it needs the value of a sequence");
        if (!hasFormOfArrayType(sequence->classifier))
            return fail(node, "has a sequence whose type is no array type");
        if (node->classifier != getElementTypeOfArrayType(sequence->classifier))
            return fail(
                node,
                "has a variable whose type is not the type of the elements of its sequence");
        return true;
    }

    /// Verify the parts of `node`, a `Conditional`: a condition, and two values of
    /// the type of the node.
    ///
    bool verifyConditional(const BodyNode* node)
    {
        if (!verifyChildren(node, {.minCount = 3, .maxCount = 3, .exprCount = 3}))
            return false;
        if (node->isPlace)
            return fail(node, "is a place");
        for (const BodyNode* child : node->children)
        {
            if (child->isPlace)
                return fail(node, "has a place where it needs a value");
        }
        const bool doValuesHaveTypeOfNode =
            doesTypeFit(node->children[1]->classifier, node->classifier) &&
            doesTypeFit(node->children[2]->classifier, node->classifier);
        if (!doValuesHaveTypeOfNode)
            return fail(node, "has a value whose type is not the type of the node");
        return true;
    }

    /// Verify the parts of `node`, an `Element`: an array, and an index that is a
    /// value.
    ///
    /// The function does not check two things that `hir.md` asks of the node, because a
    /// body node does not say which module is the core module: that the struct of the
    /// array type is the struct `Array` or the struct `Vector` of that module, and that
    /// the index has an integer type of that module. It checks that the type of the
    /// array has the form of an array type, which a vector type has as well.
    ///
    bool verifyElement(const BodyNode* node)
    {
        if (!verifyChildren(node, {.minCount = 2, .maxCount = 2, .exprCount = 2}))
            return false;
        const BodyNode* array = node->children[0];
        const BodyNode* index = node->children[1];

        // An element is a place exactly when its array is one. Lowering relies on
        // both directions: it computes the address of an element from the address of
        // its array, and the value of an element from the value of its array. The
        // checker makes no `Element` of an array that has an error.
        //
        if (node->isPlace != array->isPlace)
            return fail(node, "is a place when its array is none, or the other way around");
        if (index->isPlace)
            return fail(node, "has a place where it needs the value of an index");
        if (!hasFormOfArrayType(array->classifier))
            return fail(node, "has an array whose type is no array type");
        if (node->classifier != getElementTypeOfArrayType(array->classifier))
            return fail(node, "has a type that is not the type of the elements of its array");
        return true;
    }

    /// Verify the parts of `node`, a `BufferElement`: a buffer and an index, each a
    /// value.
    ///
    /// The function does not check three things that `hir.md` asks of the node, because
    /// a body node does not say which module is the core module:
    ///
    /// - That the struct of the type of the buffer is the struct `RWStructuredBuffer`
    ///   or the struct `StructuredBuffer` of that module
    /// - That the node is a place exactly when the program can write the buffer
    /// - That the index has an integer type of that module
    ///
    /// It checks that the type of the buffer has the form of a structured buffer type.
    ///
    bool verifyBufferElement(const BodyNode* node)
    {
        if (!verifyChildren(node, {.minCount = 2, .maxCount = 2, .exprCount = 2}))
            return false;
        const BodyNode* buffer = node->children[0];
        const BodyNode* index = node->children[1];
        if (buffer->isPlace)
            return fail(node, "has a place where it needs the value of a buffer");
        if (index->isPlace)
            return fail(node, "has a place where it needs the value of an index");
        if (!hasFormOfStructuredBufferType(buffer->classifier))
            return fail(node, "has a buffer whose type is no structured buffer type");
        if (node->classifier != getElementTypeOfStructuredBufferType(buffer->classifier))
            return fail(node, "has a type that is not the type of the elements of its buffer");
        return true;
    }

    /// Verify `node`, a `ParameterGroupElement`: a place that allows reading alone,
    /// with one part, the parameter group, which is a value.
    ///
    /// The function does not check that the struct of the type of the parameter group
    /// is the struct `ConstantBuffer` or the struct `ParameterBlock` of the core
    /// module, which `hir.md` asks of the node, because a body node does not say which
    /// module is the core module. It checks that the type has the form of a parameter
    /// group type.
    ///
    bool verifyParameterGroupElement(const BodyNode* node)
    {
        if (!verifyChildren(node, {.minCount = 1, .maxCount = 1, .exprCount = 1}))
            return false;
        const BodyNode* parameterGroup = node->children[0];
        if (parameterGroup->isPlace)
            return fail(node, "has a place where it needs the value of a parameter group");
        if (!hasFormOfParameterGroupType(parameterGroup->classifier))
            return fail(node, "has a parameter group whose type is no parameter group type");
        if (node->classifier != getElementTypeOfParameterGroupType(parameterGroup->classifier))
            return fail(node, "has a type that is not the type of the element of its group");
        if (!node->isPlace)
            return fail(node, "is no place");
        if (node->accesses != AccessSet(Access::Read))
            return fail(node, "allows an access other than reading");
        return true;
    }

    /// Verify the parts of `node`, a `Swizzle`: a vector, which is a value, and then
    /// two to four constants, each of which states the position of an element of the
    /// vector.
    ///
    /// The function does not check two things that `hir.md` asks of the node, because a
    /// body node does not say which module is the core module: that the struct of the
    /// two vector types is the struct `Vector` of that module, and that each constant
    /// has the type `Int` of that module. It checks that both types have the form of a
    /// vector type, and that each constant is an integer.
    ///
    bool verifySwizzle(const BodyNode* node)
    {
        // The node holds its vector, and then two to four constants.
        //
        if (!verifyChildren(node, {.minCount = 3, .maxCount = 5, .exprCount = kEveryChildIsExpr}))
            return false;
        if (node->isPlace)
            return fail(node, "is a place");
        const BodyNode* vector = node->children[0];
        if (vector->isPlace)
            return fail(node, "has a place where it needs the value of a vector");
        if (!hasFormOfVectorType(vector->classifier))
            return fail(node, "has a vector whose type is no vector type");
        if (!hasFormOfVectorType(node->classifier))
            return fail(node, "has a type that is no vector type");
        if (getElementTypeOfVectorType(node->classifier) !=
            getElementTypeOfVectorType(vector->classifier))
            return fail(node, "has a type with another element type than its vector");

        // The node names one element of its vector for each element of its own type.
        //
        const Index countOfNamedElements = node->children.getCount() - 1;
        const Value* elementCount = getElementCountOfVectorType(node->classifier);
        if (!isValueOfClass(elementCount, ValueClass::IntValue))
            return fail(node, "has a type whose element count is no constant");
        if (getIntegerOfIntValue(elementCount) != countOfNamedElements)
            return fail(node, "names another number of elements than its type has");

        // Each constant states the position of an element that the vector has, so the
        // element count of the vector is a constant as well: the checker makes no
        // `Swizzle` of a vector whose element count is no constant.
        //
        const Value* elementCountOfVector = getElementCountOfVectorType(vector->classifier);
        if (!isValueOfClass(elementCountOfVector, ValueClass::IntValue))
            return fail(node, "has a vector whose element count is no constant");
        for (Index i = 1; i < node->children.getCount(); i++)
        {
            const BodyNode* position = node->children[i];
            const bool isIntegerConstant =
                isConstantExpr(position) && isValueOfClass(position->value, ValueClass::IntValue);
            if (!isIntegerConstant)
                return fail(node, "names an element by something other than a constant integer");
            const int64_t integer = getIntegerOfIntValue(position->value);
            if (integer < 0 || integer >= getIntegerOfIntValue(elementCountOfVector))
                return fail(node, "names an element at a position that its vector does not have");
        }
        return true;
    }

    /// Verify the parts of `node`, a `MakeArray`: a value for each element that the
    /// type of the node states.
    ///
    bool verifyMakeArray(const BodyNode* node)
    {
        if (!verifyChildren(
                node,
                {.minCount = 0, .maxCount = kNoMaxCount, .exprCount = kEveryChildIsExpr}))
            return false;
        if (node->isPlace)
            return fail(node, "is a place");

        // As `verifyElement` does, we check that the type has the form of an array
        // type, and not which struct it refers to. The element count must be a
        // constant, because the node holds that many elements.
        //
        if (!hasFormOfArrayType(node->classifier))
            return fail(node, "has a type that is no array type");
        const Value* elementType = getElementTypeOfArrayType(node->classifier);
        const Value* elementCount = getElementCountOfArrayType(node->classifier);
        if (!isValueOfClass(elementCount, ValueClass::IntValue))
            return fail(node, "has a type whose element count is no constant");
        if (getIntegerOfIntValue(elementCount) != node->children.getCount())
            return fail(node, "has another number of elements than its type states");
        for (const BodyNode* child : node->children)
        {
            if (child->isPlace)
                return fail(node, "has a place where it needs the value of an element");
            if (!doesTypeFit(child->classifier, elementType))
                return fail(node, "has an element whose type is not the element type of its type");
        }
        return true;
    }

    /// Verify the parts of `node`, a `MakeVector`: values that state, in order, each
    /// element that the type of the node states. A part of the type of the elements
    /// states one element, and a part that is a vector of such elements states as many
    /// elements as it has.
    ///
    /// As `verifyElement` does, the function checks the forms of the vector types, and
    /// not which struct of the core module they refer to.
    ///
    bool verifyMakeVector(const BodyNode* node)
    {
        if (!verifyChildren(
                node,
                {.minCount = 0, .maxCount = kNoMaxCount, .exprCount = kEveryChildIsExpr}))
            return false;
        if (node->isPlace)
            return fail(node, "is a place");
        if (!hasFormOfVectorType(node->classifier))
            return fail(node, "has a type that is no vector type");
        const Value* elementType = getElementTypeOfVectorType(node->classifier);
        const Value* elementCount = getElementCountOfVectorType(node->classifier);
        if (!isValueOfClass(elementCount, ValueClass::IntValue))
            return fail(node, "has a type whose element count is no constant");

        int64_t statedElementCount = 0;
        for (const BodyNode* part : node->children)
        {
            if (part->isPlace)
                return fail(node, "has a place where it needs the value of a part");
            if (doesTypeFit(part->classifier, elementType))
            {
                statedElementCount++;
                continue;
            }
            if (!hasFormOfVectorType(part->classifier))
                return fail(node, "has a part that is neither an element nor a vector");
            if (getElementTypeOfVectorType(part->classifier) != elementType)
                return fail(node, "has a part that is a vector with another element type");
            const Value* elementCountOfPart = getElementCountOfVectorType(part->classifier);
            if (!isValueOfClass(elementCountOfPart, ValueClass::IntValue))
                return fail(node, "has a part that is a vector whose element count is no constant");
            statedElementCount += getIntegerOfIntValue(elementCountOfPart);
        }
        if (statedElementCount != getIntegerOfIntValue(elementCount))
            return fail(node, "states another number of elements than its type states");
        return true;
    }

    /// Verify the parts of `node`, a `MakeVectorFromScalar`: one value of the type of
    /// the elements of the type of the node, which is the value of every element.
    ///
    /// As `verifyElement` does, the function checks the form of the vector type, and
    /// not which struct of the core module it refers to.
    ///
    bool verifyMakeVectorFromScalar(const BodyNode* node)
    {
        if (!verifyChildren(node, {.minCount = 1, .maxCount = 1, .exprCount = 1}))
            return false;
        if (node->isPlace)
            return fail(node, "is a place");
        if (!hasFormOfVectorType(node->classifier))
            return fail(node, "has a type that is no vector type");
        const BodyNode* scalar = node->children[0];
        if (scalar->isPlace)
            return fail(node, "has a place where it needs the value of its elements");
        if (!doesTypeFit(scalar->classifier, getElementTypeOfVectorType(node->classifier)))
            return fail(node, "has a value whose type is not the element type of its type");
        return true;
    }

    /// Verify the parts of `node`, a `Call`, that the function type of its callee
    /// decides.
    ///
    bool verifyCall(const BodyNode* node)
    {
        if (!verifyChildren(
                node,
                {.minCount = 1, .maxCount = kNoMaxCount, .exprCount = kEveryChildIsExpr}))
            return false;
        if (node->isPlace)
            return fail(node, "is a place");

        const ConstArrayView<const BodyNode*> children = node->children;
        const Value* funcType = children[0]->classifier;
        if (!isValueOfClass(funcType, ValueClass::FuncType))
            return fail(node, "has a callee whose type is no function type");
        if (node->classifier != getResultTypeOfFuncType(funcType))
            return fail(node, "has a type that is not the result type of its callee");
        const ConstArrayView<const Value*> params = getParamsOfFuncType(funcType);
        if (children.getCount() - 1 != params.getCount())
            return fail(node, "has another number of arguments than its callee has parameters");

        for (Index i = 0; i < params.getCount(); i++)
        {
            // An `ErrorExpr` stands for an argument that the checker has reported,
            // whatever the parameter takes.
            //
            const BodyNode* argument = children[i + 1];
            if (argument->nodeClass == BodyNodeClass::ErrorExpr)
                continue;
            const PassingMode passingMode = getPassingModeOfFuncTypeParam(params[i]);
            if (argument->isPlace != doesPassingModeTakePlace(passingMode))
                return fail(
                    node,
                    "passes a place to a parameter that takes a value, or the reverse");
            if (!doesTypeFit(argument->classifier, getTypeOfFuncTypeParam(params[i])))
                return fail(node, "passes an argument whose type is not the type of its parameter");
        }
        return true;
    }

    /// Verify that the type of `node`, a `MakeTuple`, is the tuple type of the types of
    /// the expressions beneath it.
    ///
    bool verifyTypeOfTuple(const BodyNode* node)
    {
        if (!isValueOfClass(node->classifier, ValueClass::TupleType))
            return fail(node, "has a type that is no tuple type");
        const ConstArrayView<const BodyNode*> children = node->children;
        const ConstArrayView<const Value*> elementTypes = getElementsOfTupleType(node->classifier);
        if (elementTypes.getCount() != children.getCount())
            return fail(node, "has another number of elements than its type has");
        for (Index i = 0; i < children.getCount(); i++)
        {
            if (children[i]->classifier != elementTypes[i])
                return fail(node, "has an element whose type is not the element type of its type");
        }
        return true;
    }

    /// Verify that the nodes beneath `node` have the shape `shape`, and that none of
    /// them is null.
    ///
    bool verifyChildren(const BodyNode* node, const ShapeOfChildren& shape)
    {
        if (!verifyCountOfChildren(node, shape.minCount, shape.maxCount))
            return false;
        const ConstArrayView<const BodyNode*> children = node->children;
        for (Index i = 0; i < children.getCount(); i++)
        {
            if (isExpr(children[i]) != (i < shape.exprCount))
                return fail(node, "holds a statement in place of an expression, or the reverse");
            if (!isExpr(children[i]) && !isStmt(children[i]))
                return fail(node, "holds a node that is neither an expression nor a statement");
        }
        return true;
    }

    /// Verify that `node` has at least `minCount` and at most `maxCount` nodes beneath
    /// it, and that none of them is null.
    ///
    bool verifyCountOfChildren(const BodyNode* node, Index minCount, Index maxCount)
    {
        const ConstArrayView<const BodyNode*> children = node->children;
        if (children.getCount() < minCount || children.getCount() > maxCount)
            return fail(node, "has the wrong number of nodes beneath it");
        for (const BodyNode* child : children)
        {
            if (!child)
                return fail(node, "holds a null node");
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

    /// The loops and the `Switch` statements around the node that the walk is at, from
    /// the outermost.
    ///
    List<const BodyNode*> m_loopsAndSwitchesAround;

    /// The innermost `Defer` around the node that the walk is at: whether there is
    /// one, and where it stands among the statements of `m_loopsAndSwitchesAround` and
    /// among those of `m_doCatchesAround`.
    ///
    struct InnermostDefer
    {
        /// Is a `Defer` around the node that the walk is at?
        ///
        bool exists = false;

        /// The number of statements at the start of `m_loopsAndSwitchesAround` that
        /// stand around the `Defer`, or zero when `exists` does not hold.
        ///
        Index countOfLoopsAndSwitchesAround = 0;

        /// The number of statements at the start of `m_doCatchesAround` that stand
        /// around the `Defer`, or zero when `exists` does not hold.
        ///
        Index countOfDoCatchesAround = 0;
    };
    InnermostDefer m_innermostDefer;

    /// The `DoCatch` statements whose first statement the node that the walk is at
    /// stands beneath, from the outermost. A thrown error that the node gives rise to
    /// can go to a clause of one of those statements, and to no other clause.
    ///
    List<const BodyNode*> m_doCatchesAround;
};

} // namespace

bool verifyBodyNode(const BodyNode* node, StringBuilder& outProblem)
{
    // The walk tests each call when it is at the node that holds the call. `node` is
    // the root of the walk, which no node holds, so we test here whether `node` itself
    // is a call of a function that throws.
    //
    if (isCallOfThrowingFunction(node))
    {
        outProblem << "a call of a function that throws is held by no `Try`";
        return false;
    }
    BodyVerifier verifier(outProblem);
    return verifier.verifyNode(node);
}

} // namespace SlangRemastered
