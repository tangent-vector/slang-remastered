// slang-remastered-statements.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"
#include "slang-remastered/front-end/checker/slang-remastered-lookup.h"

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
// The statements of a block are checked in the order of the source text, because a
// local variable is in scope only after the statement that declares it. We keep that
// rule with the scopes themselves: a statement that declares a variable gives the
// statements after it a new scope, which holds the variable and has the scope before
// it as its parent. A lookup from a later statement therefore finds the variable, and
// a lookup from an earlier one does not.
//
// What the checker knows about a local variable while it checks a body, which is the
// type of the variable and the accesses that it allows, is held in the body context
// and is not a fact of an analysis: only the code of that body can name the variable,
// so no other analysis asks about it.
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

const CSTTypeAscriptionClause* getTypeAscriptionOfVariable(const CSTNode* declaration)
{
    if (auto variable = as<CSTVariableDeclaration>(declaration))
        return variable->typeAscription;
    if (auto programParameter = as<CSTProgramParameterDeclaration>(declaration))
        return programParameter->typeAscription;
    auto parameter = as<CSTParameterDeclaration>(declaration);
    SLANG_ASSERT(parameter);
    return parameter->typeAscription;
}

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

InstanceSource getInstanceSourceOfCallable(const DeclBinding* binding)
{
    // The callables are the declarations that have a body to check.
    //
    const DeclContentClass leafClass = getLeafContent(binding)->contentClass;
    SLANG_ASSERT(doesContentClassHaveAnalysis(leafClass, Analysis::Body));
    if (leafClass == DeclContentClass::Constructor)
        return InstanceSource::Result;

    // A member of a module has no instance to be called on, and neither has a member
    // of a type when the member carries the modifier `static`.
    //
    if (binding->scope->owner->contentClass == DeclContentClass::Module)
        return InstanceSource::None;
    if (hasStaticModifier(binding))
        return InstanceSource::None;
    return InstanceSource::Receiver;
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

    // A program parameter gets its value from outside the program, and code cannot
    // change it.
    //
    if (is<CSTProgramParameterDeclaration>(binding->syntaxNode))
        return Access::Read;

    // Of the other variables, a `var` can change after it gets its first value, and a
    // `let` cannot.
    //
    auto variable = as<CSTVariableDeclaration>(binding->syntaxNode);
    SLANG_ASSERT(variable);
    const UnownedStringSlice keyword =
        getSpellingOrEmpty(*binding->tree, variable->variableKeyword);
    if (keyword == UnownedStringSlice("var"))
        return Access::Everything;
    return Access::Read;
}

BodyNode* Checker::createErrorStmt(const CSTNode* syntaxNode)
{
    return createNode(BodyNodeClass::ErrorStmt, syntaxNode);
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

    // The names of the body are looked up from the parameter scope of the callable, so
    // that a lookup finds the parameters. The scopes around that scope hold the
    // generic parameters of the callable, when it has any, and then the declarations
    // around the callable.
    //
    BodyContext body;
    body.callable = content;
    CheckContext context;
    context.run = &run;
    context.scope = content->parameterScope;
    context.tree = binding->tree;
    context.body = &body;

    // A `return` statement of the body returns a value of the result type of the
    // function, unless the callable is a constructor.
    //
    const Value* funcType = requireFact(&run, Analysis::Signature, binding).value;
    const Value* resultTypeOfFunction = getResultTypeOfFuncType(funcType);
    body.resultType = resultTypeOfFunction;
    const DeclContent* owner = binding->scope->owner;
    switch (getInstanceSourceOfCallable(binding))
    {
    case InstanceSource::None:
        break;

    // A constructor fills in the instance that it returns. The type of the instance
    // is the result type of the function, the body can do anything with the instance,
    // and a `return` statement of the body returns nothing.
    //
    case InstanceSource::Result:
        body.typeOfThis = resultTypeOfFunction;
        body.accessesOfThis = Access::Everything;
        body.resultType = m_values.getUnitType();
        break;

    // A function that is called on an instance can read the instance.
    //
    case InstanceSource::Receiver:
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
        body.typeOfThis = getTypeOfInstancesFromInside(context, owner, getRangeToReport(binding));
        body.accessesOfThis = Access::Read;
        break;
    }

    // A diagnostic has reported an instance whose type has an error. A body with such
    // an instance has no checked body: each use of `this` and of a field in it would
    // otherwise get a report for that one mistake.
    //
    if (body.typeOfThis && doesTypeHaveError(body.typeOfThis))
        return result;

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

    // The names of the initial value are looked up from the scope from which the names
    // of the type of the variable are. The initial value is part of no function body,
    // so its body context has no callable, no local variables, and no instance.
    //
    BodyContext body;
    CheckContext context;
    context.run = &run;
    context.scope = getScopeOfSignature(binding);
    context.tree = binding->tree;
    context.body = &body;

    // A variable that states its type takes an initial value of that type. A variable
    // that states none takes its type from the initial value: the initial value is
    // settled here, and the analysis `Signature` gives the variable the type of the
    // settled expression.
    //
    const PreparedTerm prepared = prepareTerm(context, term);
    if (getTypeAscriptionOfVariable(binding->syntaxNode))
    {
        const Value* type = requireFact(&run, Analysis::Signature, binding).value;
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

/// Check the block `block`.
///
/// A variable that a statement of the block declares is in scope for the statements
/// after it in the block, and for nothing after the block.
///
BodyNode* Checker::checkBlock(const CheckContext& context, const CSTBlockStatement* block)
{
    // A statement that declares a variable replaces the scope of this copy of the
    // context, and leaves the scope of `context` as it is.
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
    BodyNode* node = createNode(BodyNodeClass::BlockStmt, block);
    setChildren(node, statements);
    return node;
}

/// Check `statement`, and leave the scope of `context` as it is.
///
/// A binding statement that is checked here declares a variable that no later
/// statement can name. `checkBlock` checks the binding statements of a block with
/// `checkBindingStatement` instead, so that the variable is in scope for the rest of
/// the block.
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
        return createErrorStmt(statement);

    default:
        break;
    }

    // A statement of any other class has a first token to report: the parser creates
    // a statement without tokens only as an `ErrorStatement`.
    //
    SLANG_ASSERT(!statement->isEmpty());
    diagnoseNotSupportedYet(
        context,
        "a statement of this kind",
        getRangeOfToken(*context.tree, statement->firstToken));
    return createErrorStmt(statement);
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

    // The parser creates a binding statement only when it has read a binding.
    //
    SLANG_ASSERT(!binding->hasFlag(CSTNodeFlag::IsMissing));

    // A pattern that is a name declares one variable. A pattern that takes a tuple
    // apart declares several, which we do not handle yet, and the parser has reported
    // an erroneous pattern.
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
        return createErrorStmt(statement);
    }

    // The initial value is checked before the variable is in scope, so that it cannot
    // refer to the variable. It takes the type that the pattern states, and gives the
    // variable its type when the pattern states none.
    //
    const Value* type = nullptr;
    if (pattern->typeAscription)
        type = checkTypeTerm(context, pattern->typeAscription->type);
    BodyNode* initialValue = nullptr;
    if (binding->initialValue)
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

    // A `var` can change after it gets its first value, and a `let` cannot.
    //
    const UnownedStringSlice keyword = getSpellingOrEmpty(tree, binding->variableKeyword);
    const bool isVar = keyword == UnownedStringSlice("var");
    const AccessSet accesses = isVar ? AccessSet(Access::Everything) : AccessSet(Access::Read);

    BodyNode* node =
        createNode(isVar ? BodyNodeClass::LocalVar : BodyNodeClass::LocalLet, statement);
    node->binding = createLocalVariable(context, pattern, type, accesses);
    node->type = type;
    if (initialValue)
        setChild(node, initialValue);
    return node;
}

/// Create the local variable that `pattern` declares, with the type `type` and the
/// accesses `accesses`, and make the scope of `context` a scope that holds the
/// variable.
///
/// Returns the binding of the variable. The code that `context` checks must be the
/// body of a callable.
///
const DeclBinding* Checker::createLocalVariable(
    CheckContext& context,
    const CSTNameBindingPattern* pattern,
    const Value* type,
    AccessSet accesses)
{
    // The variable has a binding of its own, in a scope of its own. No content holds
    // that scope as its parameter scope or as its member scope, so the owner of the
    // scope is the callable whose body declares the variable.
    //
    const DeclContent* callable = context.body->callable;
    SLANG_ASSERT(callable);
    DeclBinding* localBinding = createInArena<DeclBinding>();
    DeclContent* localContent = createInArena<DeclContent>();
    Scope* localScope = createInArena<Scope>();

    localContent->contentClass = DeclContentClass::LocalBinding;
    localContent->binding = localBinding;
    localBinding->scope = localScope;
    localBinding->tree = context.tree;
    localBinding->syntaxNode = pattern;
    localBinding->content = localContent;

    const DeclBinding* const bindingOfScope = localBinding;
    const ConstArrayView<const DeclBinding*> bindingsOfScope =
        makeConstArrayView(m_compileScope.arena.allocateAndCopyArray(&bindingOfScope, 1), 1);
    localScope->parent = context.scope;
    localScope->owner = callable;
    localScope->bindings = bindingsOfScope;

    // A pattern that is `_` declares a variable without a name, which no lookup finds.
    //
    const UnownedStringSlice name = getSpellingOrEmpty(*context.tree, pattern->name);
    if (name != UnownedStringSlice("_"))
    {
        localBinding->name = name;
        localBinding->nameToken = pattern->name;
        localScope->bindingsByName = bindingsOfScope;
    }

    // The variable is in scope from here on, and the body context holds what the
    // checker knows about it.
    //
    LocalInfo local;
    local.type = type;
    local.accesses = accesses;
    context.body->locals.add(localBinding, local);
    context.scope = localScope;
    return localBinding;
}

/// Check the assignment `statement`.
///
BodyNode* Checker::checkAssignment(
    const CheckContext& context,
    const CSTAssignmentStatement* statement)
{
    // The parser creates an assignment statement only when it has read an assignment.
    //
    const CSTAssignment* assignment = statement->assignment;
    SLANG_ASSERT(!assignment->hasFlag(CSTNodeFlag::IsMissing));

    // The target is a place that allows writing, and the value has the type of what the
    // place holds. The value is checked even when the target has an error, so that an
    // error in it is reported.
    //
    const PreparedTerm target = settleTerm(context, prepareTerm(context, assignment->target));
    const PreparedTerm value = prepareTerm(context, assignment->value);
    if (target.kind == PreparedTerm::Kind::Error)
    {
        settleTermAsValue(context, value);
        return createErrorStmt(statement);
    }
    const bool isWritablePlace =
        target.kind == PreparedTerm::Kind::Place && (target.accesses & Access::Write) != 0;
    if (!isWritablePlace)
    {
        diagnose(
            context,
            Diagnostics::AssignNonLvalue{
                .expr = getRangeOfNode(*context.tree, assignment->target)});
        settleTermAsValue(context, value);
        return createErrorStmt(statement);
    }

    List<const BodyNode*> children;
    children.add(target.expr);
    children.add(checkTerm(context, value, target.type));
    BodyNode* node = createNode(BodyNodeClass::Write, statement);
    setChildren(node, children);
    return node;
}

/// Check the expression statement `statement`.
///
BodyNode* Checker::checkExpressionStatement(
    const CheckContext& context,
    const CSTExpressionStatement* statement)
{
    // A statement runs an expression for what the expression does. A value that the
    // expression computes would be lost, so only an expression that gives nothing can
    // be a statement.
    //
    const CSTTerm* term = statement->expression;
    BodyNode* expr = settleTermAsValue(context, prepareTerm(context, term));
    const bool givesNothing = expr->type == m_values.getUnitType() || doesTypeHaveError(expr->type);
    if (!givesNothing)
    {
        diagnose(
            context,
            Diagnostics::ValueNotUsed{.location = getRangeOfNode(*context.tree, term)});
    }

    BodyNode* node = createNode(BodyNodeClass::ExprStmt, statement);
    setChild(node, expr);
    return node;
}

/// Check the condition `clause` of an `if` statement or of a loop, and return the
/// expression that computes it.
///
BodyNode* Checker::checkCondition(const CheckContext& context, const CSTConditionClause* clause)
{
    // The parser has reported a condition clause that the source text lacks.
    //
    if (clause->hasFlag(CSTNodeFlag::IsMissing))
        return createErrorExpr(clause);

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
        return createErrorExpr(clause);
    }
    return checkTerm(context, prepareTerm(context, condition->expression), getCoreType("Bool"));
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
    BodyNode* node = createNode(BodyNodeClass::If, statement);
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
    BodyNode* node = createNode(BodyNodeClass::While, statement);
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
    BodyNode* node = createNode(BodyNodeClass::Return, statement);

    // A `return` with a value gives the function its result, which has the result type
    // of the function. A `return` without one fits a function that returns nothing.
    //
    if (statement->value)
    {
        setChild(node, checkTerm(context, prepareTerm(context, statement->value), resultType));
        return node;
    }
    const bool returnsNothing =
        resultType == m_values.getUnitType() || doesTypeHaveError(resultType);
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
        return createErrorStmt(statement);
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
        return createErrorStmt(statement);
    }
    BodyNode* node =
        createNode(breakStatement ? BodyNodeClass::Break : BodyNodeClass::Continue, statement);
    node->target = loop;
    return node;
}

} // namespace SlangRemastered
