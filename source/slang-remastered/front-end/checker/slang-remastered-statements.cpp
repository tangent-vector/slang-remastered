// slang-remastered-statements.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"
#include "slang-remastered/front-end/checker/slang-remastered-lookup.h"
#include "slang-remastered/front-end/parser/slang-remastered-operators.h"

//
// # Checking Statements and Bodies
//
// This file implements the two analyses whose facts are body nodes, and the checking of
// the statements of a function body.
//
// - `Body` checks the block of a function, of an entry point or of a constructor.
// - `Initializer` checks the initial value of a variable, or the default value of a
//   parameter, against the type that the declaration states, when it states one.
//
// A statement is checked in the order of the source text, because a local variable is
// in scope only after the statement that declares it. We keep that rule with the
// scopes themselves: a statement that declares a variable gives the statements after
// it a new scope, which holds the variable and has the scope before it as its parent.
// A lookup from a later statement therefore finds the variable, and a lookup from an
// earlier one does not.
//
// What the checker knows about a local variable, which is its type and the accesses
// that it allows, is part of the body and not a fact of an analysis: the analysis that
// checks the body is the only code that can use the variable.
//

namespace SlangRemastered
{

namespace
{

/// Get the block that is the body of the callable `declaration`, or null when the
/// declaration has no body.
///
const CSTBlockStatement* getBodyOfCallable(const CSTNode* declaration)
{
    if (auto function = as<CSTFunctionDeclaration>(declaration))
        return function->body;
    if (auto entryPoint = as<CSTEntryPointDeclaration>(declaration))
        return entryPoint->body;
    auto constructor = as<CSTConstructorDeclaration>(declaration);
    SLANG_ASSERT(constructor);
    return constructor->body;
}

/// Get the term of the initial value of the variable `declaration`, or of the default
/// value of the parameter `declaration`, or null when the declaration has none.
///
const CSTTerm* getInitialValueOfVariable(const CSTNode* declaration)
{
    if (auto variable = as<CSTVariableDeclaration>(declaration))
        return variable->initialValue ? variable->initialValue->value : nullptr;
    if (auto programParameter = as<CSTProgramParameterDeclaration>(declaration))
        return programParameter->initialValue ? programParameter->initialValue->value : nullptr;
    auto parameter = as<CSTParameterDeclaration>(declaration);
    SLANG_ASSERT(parameter);
    return parameter->defaultValue ? parameter->defaultValue->value : nullptr;
}

/// Does the variable `declaration` state its type?
///
bool doesVariableStateType(const CSTNode* declaration)
{
    if (auto variable = as<CSTVariableDeclaration>(declaration))
        return variable->typeAscription != nullptr;
    if (auto programParameter = as<CSTProgramParameterDeclaration>(declaration))
        return programParameter->typeAscription != nullptr;
    return true;
}

/// Does the declaration of `binding` carry the modifier `static`?
///
bool hasStaticModifier(const DeclBinding* binding)
{
    auto declaration = as<CSTDeclaration>(binding->syntaxNode);
    SLANG_ASSERT(declaration);
    for (Index i = 0; i < declaration->modifiers.getCount(); i++)
    {
        if (is<CSTStaticModifier>(declaration->modifiers[i]))
            return true;
    }
    return false;
}

} // namespace

InstanceOfCallable getInstanceOfCallable(const DeclBinding* binding)
{
    if (getLeafContent(binding)->contentClass == DeclContentClass::Constructor)
        return InstanceOfCallable::Result;

    // A member of a module has no instance to be called on, and a member of a type
    // that carries `static` is called on none.
    //
    if (binding->scope->owner->contentClass == DeclContentClass::Module)
        return InstanceOfCallable::None;
    if (hasStaticModifier(binding))
        return InstanceOfCallable::None;
    return InstanceOfCallable::Receiver;
}

AccessSet getAccessesOfVariable(const DeclBinding* binding)
{
    // A parameter allows what its passing mode lets the callee do with the argument.
    //
    if (getLeafContent(binding)->contentClass == DeclContentClass::Param)
    {
        switch (getPassingModeOfParameter(binding))
        {
        case PassingMode::In:
        case PassingMode::Borrow:
            return Access::Read;
        case PassingMode::Out:
        case PassingMode::InOut:
        case PassingMode::Ref:
            return Access::Everything;
        }
        SLANG_UNREACHABLE("a parameter has no passing mode");
    }

    // A `var` can change after it gets its first value, and a `let` or a `param`
    // cannot.
    //
    auto variable = as<CSTVariableDeclaration>(binding->syntaxNode);
    if (!variable)
        return Access::Read;
    const UnownedStringSlice keyword =
        getSpellingOrEmpty(*binding->tree, variable->variableKeyword);
    if (keyword == UnownedStringSlice("var"))
        return Access::Everything;
    return Access::Read;
}

BodyNode* Checker::newErrorStmt(const CSTNode* origin)
{
    return newNode(BodyNodeClass::ErrorStmt, origin);
}

// ## The Analyses
//

AnalysisResult Checker::computeBody(AnalysisRun& run)
{
    SLANG_ASSERT(run.key.analysis == Analysis::Body);
    const DeclBinding* binding = run.key.binding;
    const DeclContent* content = getLeafContent(binding);

    // A function without a body, such as a function of the core module, has no checked
    // body either.
    //
    AnalysisResult result;
    const CSTBlockStatement* block = getBodyOfCallable(binding->syntaxNode);
    if (!block)
        return result;

    // The body sees the parameters of the callable, whose scope has the generic
    // parameters and then the scope of the declaration around it.
    //
    BodyContext body;
    body.callable = content;
    CheckContext context;
    context.run = &run;
    context.scope = content->parameterScope;
    context.tree = binding->tree;
    context.body = &body;

    const Value* funcType = require(&run, Analysis::Signature, binding).value;
    body.resultType = getResultTypeOfFuncType(funcType);
    const DeclContent* owner = binding->scope->owner;
    switch (getInstanceOfCallable(binding))
    {
    case InstanceOfCallable::None:
        break;

    // A constructor fills in the instance that it returns, so its body returns
    // nothing, and can do anything with the instance.
    //
    case InstanceOfCallable::Result:
        body.typeOfThis = body.resultType;
        body.accessesOfThis = Access::Everything;
        body.resultType = m_values.getUnitType();
        break;

    // A function that is called on an instance can read the instance.
    //
    case InstanceOfCallable::Receiver:
        if (owner->contentClass != DeclContentClass::Struct)
        {
            // A member of an enum, of an interface or of an extension works on an
            // instance whose type we do not compute yet, and its body cannot be
            // checked without it.
            //
            diagnoseNotSupportedYet(
                context,
                "the body of a member of an enum, of an interface or of an extension",
                getRangeToReport(binding));
            return result;
        }
        body.typeOfThis =
            getReferenceFromInside(context, owner->binding, getRangeToReport(binding));
        body.accessesOfThis = Access::Read;
        break;
    }

    // An instance whose type has an error is no instance that the body can use.
    //
    if (body.typeOfThis == m_values.getErrorValue())
        body.typeOfThis = nullptr;

    result.node = checkBlock(context, block);
    return result;
}

AnalysisResult Checker::computeInitializer(AnalysisRun& run)
{
    SLANG_ASSERT(run.key.analysis == Analysis::Initializer);
    const DeclBinding* binding = run.key.binding;

    AnalysisResult result;
    const CSTTerm* term = getInitialValueOfVariable(binding->syntaxNode);
    if (!term)
        return result;

    // The initial value is looked up from where the type of the variable is, and it is
    // part of no function body, so it has no local variables, and no instance.
    //
    BodyContext body;
    CheckContext context;
    context.run = &run;
    context.tree = binding->tree;
    context.body = &body;
    context.scope = binding->scope;
    if (getLeafContent(binding)->contentClass == DeclContentClass::Param)
        context.scope = binding->scope->parent;

    // A variable that states its type takes an initial value of that type. A variable
    // that states none takes its type from the initial value, so the initial value is
    // settled, and the analysis `Signature` reads its type.
    //
    const PreparedTerm prepared = prepareTerm(context, term);
    if (doesVariableStateType(binding->syntaxNode))
    {
        const Value* type = require(&run, Analysis::Signature, binding).value;
        result.node = checkTerm(context, prepared, type);
    }
    else
    {
        result.node = settleTermAsValue(context, prepared);
    }
    return result;
}

// ## Statements
//

/// Check the block `block`, in a scope of its own.
///
BodyNode* Checker::checkBlock(const CheckContext& context, const CSTBlockStatement* block)
{
    // A statement that declares a variable replaces the scope of this copy of the
    // context, so the variable is in scope for the rest of the block, and for nothing
    // after the block.
    //
    CheckContext blockContext = context;
    List<const BodyNode*> statements;
    for (Index i = 0; i < block->statements.getCount(); i++)
    {
        const CSTStatement* statement = block->statements[i];
        if (auto bindingStatement = as<CSTBindingStatement>(statement))
            statements.add(checkBindingStatement(blockContext, bindingStatement));
        else
            statements.add(checkStatement(blockContext, statement));
    }
    BodyNode* node = newNode(BodyNodeClass::BlockStmt, block);
    setChildren(node, statements);
    return node;
}

/// Check `statement`, which is not a statement that declares a variable for the
/// statements after it.
///
BodyNode* Checker::checkStatement(const CheckContext& context, const CSTStatement* statement)
{
    switch (statement->nodeClass)
    {
    case CSTNodeClass::BlockStatement:
        return checkBlock(context, static_cast<const CSTBlockStatement*>(statement));

    // A binding statement that is the whole body of an `if` or of a loop declares a
    // variable that nothing can use, in a scope that ends with the statement.
    //
    case CSTNodeClass::BindingStatement:
        {
            CheckContext bindingContext = context;
            return checkBindingStatement(
                bindingContext,
                static_cast<const CSTBindingStatement*>(statement));
        }

    case CSTNodeClass::AssignmentStatement:
        return checkAssignment(context, static_cast<const CSTAssignmentStatement*>(statement));

    case CSTNodeClass::ExpressionStatement:
        return checkExpressionStatement(
            context,
            static_cast<const CSTExpressionStatement*>(statement));

    case CSTNodeClass::IfStatement:
        return checkIf(context, static_cast<const CSTIfStatement*>(statement));

    case CSTNodeClass::WhileStatement:
        return checkWhile(context, static_cast<const CSTWhileStatement*>(statement));

    case CSTNodeClass::ReturnStatement:
        return checkReturn(context, static_cast<const CSTReturnStatement*>(statement));

    case CSTNodeClass::BreakStatement:
    case CSTNodeClass::ContinueStatement:
        return checkJump(context, statement);

    // The parser has reported an erroneous statement.
    //
    case CSTNodeClass::ErrorStatement:
        return newErrorStmt(statement);

    default:
        break;
    }
    if (!statement->isEmpty())
    {
        diagnoseNotSupportedYet(
            context,
            "a statement of this kind",
            getRangeOfToken(*context.tree, statement->firstToken));
    }
    return newErrorStmt(statement);
}

/// Check the binding statement `statement`, and make the scope of `context` a scope
/// that holds the variable that the statement declares.
///
BodyNode* Checker::checkBindingStatement(
    CheckContext& context,
    const CSTBindingStatement* statement)
{
    const CSTBinding* binding = statement->binding;
    const SyntaxTree& tree = *context.tree;

    // The parser has reported a binding that the source text lacks.
    //
    if (binding->hasFlag(CSTNodeFlag::IsMissing))
        return newErrorStmt(statement);

    // A pattern that is a name declares one variable. A pattern that takes a tuple
    // apart declares several, which we do not handle yet.
    //
    auto pattern = as<CSTNameBindingPattern>(binding->pattern);
    if (!pattern)
    {
        if (!is<CSTErrorBindingPattern>(binding->pattern))
        {
            diagnoseNotSupportedYet(
                context,
                "a pattern that is not a name",
                getRangeOfNode(tree, binding->pattern));
        }
        return newErrorStmt(statement);
    }

    // The initial value is checked before the variable is in scope, so that it cannot
    // refer to the variable. It takes the type that the pattern states, and gives the
    // variable its type when the pattern states none.
    //
    const Value* type = nullptr;
    if (pattern->typeAscription && pattern->typeAscription->type)
        type = checkTypeTerm(context, pattern->typeAscription->type);
    BodyNode* initialValue = nullptr;
    if (binding->initialValue && binding->initialValue->value)
    {
        const PreparedTerm prepared = prepareTerm(context, binding->initialValue->value);
        if (type)
            initialValue = checkTerm(context, prepared, type);
        else
            initialValue = settleTermAsValue(context, prepared);
    }
    if (!type && initialValue)
        type = initialValue->type;
    if (!type)
    {
        diagnose(
            context,
            Diagnostics::VariableNeedsTypeOrInitialValue{
                .name = getRangeOfToken(tree, pattern->name)});
        type = m_values.getErrorValue();
    }

    const UnownedStringSlice keyword = getSpellingOrEmpty(tree, binding->variableKeyword);
    const bool isVar = keyword == UnownedStringSlice("var");

    // The variable has a binding of its own, in a scope of its own, which the body
    // owns. A pattern that is `_` declares a variable that has no name, which no lookup
    // finds.
    //
    MemoryArena& arena = m_compileScope.arena;
    DeclBinding* localBinding =
        new (arena.allocateAligned(sizeof(DeclBinding), alignof(DeclBinding))) DeclBinding();
    DeclContent* localContent =
        new (arena.allocateAligned(sizeof(DeclContent), alignof(DeclContent))) DeclContent();
    Scope* localScope = new (arena.allocateAligned(sizeof(Scope), alignof(Scope))) Scope();

    const UnownedStringSlice name = getSpellingOrEmpty(tree, pattern->name);
    const bool hasName = name != UnownedStringSlice("_");
    localContent->contentClass = DeclContentClass::LocalBinding;
    localContent->binding = localBinding;
    localBinding->scope = localScope;
    localBinding->tree = context.tree;
    localBinding->syntaxNode = pattern;
    localBinding->content = localContent;
    if (hasName)
    {
        localBinding->name = name;
        localBinding->nameToken = pattern->name;
    }

    const DeclBinding* const bindingOfScope = localBinding;
    const ConstArrayView<const DeclBinding*> bindingsOfScope =
        makeConstArrayView(arena.allocateAndCopyArray(&bindingOfScope, 1), 1);
    localScope->parent = context.scope;
    localScope->owner = context.body->callable;
    localScope->bindings = bindingsOfScope;
    if (hasName)
        localScope->bindingsByName = bindingsOfScope;

    LocalInfo local;
    local.type = type;
    local.accesses = isVar ? AccessSet(Access::Everything) : AccessSet(Access::Read);
    context.body->locals.add(localBinding, local);
    context.scope = localScope;

    BodyNode* node = newNode(isVar ? BodyNodeClass::LocalVar : BodyNodeClass::LocalLet, statement);
    node->binding = localBinding;
    node->type = type;
    if (initialValue)
    {
        List<const BodyNode*> children;
        children.add(initialValue);
        setChildren(node, children);
    }
    return node;
}

/// Check the assignment `statement`.
///
BodyNode* Checker::checkAssignment(
    const CheckContext& context,
    const CSTAssignmentStatement* statement)
{
    const CSTAssignment* assignment = statement->assignment;
    if (assignment->hasFlag(CSTNodeFlag::IsMissing))
        return newErrorStmt(statement);

    // The target is a place that allows writing, and the value has the type of what the
    // place holds. The value is checked even when the target has an error, so that an
    // error in it is reported.
    //
    const PreparedTerm target = settleTerm(context, prepareTerm(context, assignment->target));
    const PreparedTerm value = prepareTerm(context, assignment->value);
    if (target.kind == PreparedTerm::Kind::Error)
    {
        settleTermAsValue(context, value);
        return newErrorStmt(statement);
    }
    const bool isWritablePlace =
        target.kind == PreparedTerm::Kind::Location && (target.accesses & Access::Write) != 0;
    if (!isWritablePlace)
    {
        diagnose(
            context,
            Diagnostics::AssignNonLvalue{
                .expr = getRangeOfNode(*context.tree, assignment->target)});
        settleTermAsValue(context, value);
        return newErrorStmt(statement);
    }

    List<const BodyNode*> children;
    children.add(target.expr);
    children.add(checkTerm(context, value, target.type));
    BodyNode* node = newNode(BodyNodeClass::Write, statement);
    setChildren(node, children);
    return node;
}

/// Check the expression statement `statement`.
///
BodyNode* Checker::checkExpressionStatement(
    const CheckContext& context,
    const CSTExpressionStatement* statement)
{
    const CSTTerm* term = statement->expression;
    if (term->hasFlag(CSTNodeFlag::IsMissing))
        return newErrorStmt(statement);
    const SourceRange range = getRangeOfNode(*context.tree, term);

    // A compound assignment, such as `a += b`, is an infix term whose operator writes
    // to its first operand, and no function of the core module implements one yet.
    //
    if (auto infix = as<CSTInfixTerm>(term))
    {
        const LexemeKind operatorKind =
            context.tree->tokenList->tokens[infix->operatorToken].getKind();
        if (getOperatorInfo(operatorKind).infixGroup == InfixOperatorGroup::CompoundAssignment)
        {
            diagnoseNotSupportedYet(context, "a compound assignment", range);
            return newErrorStmt(statement);
        }
    }

    // A statement runs an expression for what the expression does. A value that the
    // expression computes would be lost, so only an expression that gives nothing can
    // be a statement.
    //
    BodyNode* expr = settleTermAsValue(context, prepareTerm(context, term));
    const bool givesNothing =
        expr->type == m_values.getUnitType() || expr->type == m_values.getErrorValue();
    if (!givesNothing)
        diagnose(context, Diagnostics::ValueNotUsed{.location = range});

    List<const BodyNode*> children;
    children.add(expr);
    BodyNode* node = newNode(BodyNodeClass::ExprStmt, statement);
    setChildren(node, children);
    return node;
}

/// Check the condition `clause` of an `if` statement or of a loop, and return the
/// expression that computes it.
///
BodyNode* Checker::checkCondition(const CheckContext& context, const CSTConditionClause* clause)
{
    if (clause->hasFlag(CSTNodeFlag::IsMissing))
        return newErrorExpr(clause);

    // A condition that is an expression is a `Bool`. A condition that binds a variable
    // tests a value of an optional type, which needs a generic of the core module.
    //
    auto condition = as<CSTExpressionCondition>(clause->condition);
    if (!condition)
    {
        diagnoseNotSupportedYet(
            context,
            "a condition that binds a variable",
            getRangeOfNode(*context.tree, clause));
        return newErrorExpr(clause);
    }
    return checkTerm(
        context,
        prepareTerm(context, condition->expression),
        getTypeOfCoreModule("Bool"));
}

/// Check the `if` statement `statement`.
///
BodyNode* Checker::checkIf(const CheckContext& context, const CSTIfStatement* statement)
{
    List<const BodyNode*> children;
    children.add(checkCondition(context, statement->condition));
    children.add(checkStatement(context, statement->body));
    if (statement->elseClause)
        children.add(checkStatement(context, statement->elseClause->body));
    BodyNode* node = newNode(BodyNodeClass::If, statement);
    setChildren(node, children);
    return node;
}

/// Check the `while` statement `statement`.
///
BodyNode* Checker::checkWhile(const CheckContext& context, const CSTWhileStatement* statement)
{
    // The node of the loop exists before its body is checked, so that a `break` or a
    // `continue` in the body can name the loop.
    //
    BodyNode* node = newNode(BodyNodeClass::While, statement);
    List<const BodyNode*> children;
    children.add(checkCondition(context, statement->condition));

    BodyNode* loopAround = context.body->innermostLoop;
    context.body->innermostLoop = node;
    children.add(checkStatement(context, statement->body));
    context.body->innermostLoop = loopAround;

    setChildren(node, children);
    return node;
}

/// Check the `return` statement `statement`.
///
BodyNode* Checker::checkReturn(const CheckContext& context, const CSTReturnStatement* statement)
{
    const Value* resultType = context.body->resultType;
    BodyNode* node = newNode(BodyNodeClass::Return, statement);

    // A `return` with a value gives the function its result, which has the result type
    // of the function. A `return` without one fits a function that returns nothing.
    //
    if (statement->value)
    {
        List<const BodyNode*> children;
        children.add(checkTerm(context, prepareTerm(context, statement->value), resultType));
        setChildren(node, children);
        return node;
    }
    const bool returnsNothing =
        resultType == m_values.getUnitType() || resultType == m_values.getErrorValue();
    if (!returnsNothing)
    {
        diagnose(
            context,
            Diagnostics::ReturnNeedsExpression{
                .stmt = getRangeOfToken(*context.tree, statement->returnKeyword)});
    }
    return node;
}

/// Check `statement`, a `break` or a `continue` statement.
///
BodyNode* Checker::checkJump(const CheckContext& context, const CSTStatement* statement)
{
    const SourceRange range = getRangeOfToken(*context.tree, statement->firstToken);
    auto breakStatement = as<CSTBreakStatement>(statement);
    auto continueStatement = as<CSTContinueStatement>(statement);

    // A jump with a label names a labeled statement, which we do not handle yet.
    //
    const TokenIndex label = breakStatement ? breakStatement->label : continueStatement->label;
    if (label != kNoToken)
    {
        diagnoseNotSupportedYet(context, "a jump to a label", range);
        return newErrorStmt(statement);
    }

    // Without a label, a jump leaves or continues the innermost loop around it.
    //
    BodyNode* loop = context.body->innermostLoop;
    if (!loop)
    {
        if (breakStatement)
            diagnose(context, Diagnostics::BreakOutsideLoop{.stmt = range});
        else
            diagnose(context, Diagnostics::ContinueOutsideLoop{.stmt = range});
        return newErrorStmt(statement);
    }
    BodyNode* node =
        newNode(breakStatement ? BodyNodeClass::Break : BodyNodeClass::Continue, statement);
    node->target = loop;
    return node;
}

} // namespace SlangRemastered
