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
// A `break` or a `continue` finds the loop that it leaves or continues through the jump
// targets of the body context: the loops and the statements with labels around the
// statement that the checker is at, from the outermost. The list holds exactly those
// statements, because each function that checks one of them adds a target before it
// checks the statement beneath, and removes the target afterward: `checkLabeledStatement`
// for a label, and `checkBodyOfLoop` for a loop without a label. A loop with labels has
// the targets of its labels and no other, and `checkBodyOfLoop` gives each of them the
// node of the loop. `checkJump` takes the innermost target that has the label of the
// jump, or the innermost loop for a jump without a label, and reports a jump that
// finds no target, or one that is no loop. Each function that checks a loop creates
// the node of the loop before it checks the body, so that a jump in the body can name
// the node.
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

/// Get the statement beneath the label of `labeledStatement`, and beneath every other
/// label that stands between that label and the statement.
///
const CSTStatement* getStatementBeneathLabels(const CSTLabeledStatement* labeledStatement)
{
    const CSTStatement* statement = labeledStatement->statement;
    while (auto innerLabeledStatement = as<CSTLabeledStatement>(statement))
        statement = innerLabeledStatement->statement;
    return statement;
}

/// Find, among `targets`, the target that a jump names: the innermost statement with
/// the label `label`, or the innermost loop for a jump without a label, for which
/// `label` is empty. `targets` lists the targets from the outermost.
///
/// Returns null when no target is the one that the jump names.
///
const JumpTarget* findTargetOfJump(const List<JumpTarget>& targets, UnownedStringSlice label)
{
    const bool hasLabel = label.getLength() != 0;
    for (Index i = targets.getCount() - 1; i >= 0; i--)
    {
        const JumpTarget& target = targets[i];
        if (hasLabel && target.label == label)
            return &target;
        if (!hasLabel && target.loop)
            return &target;
    }
    return nullptr;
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

    // A function that is called on an instance can read the instance, whose type the
    // function type gives.
    //
    case InstanceSource::Receiver:
        body.typeOfThis = getTypeOfInstanceParamOfFuncType(funcType, binding);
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
        statements.add(checkStatementAndExtendScope(blockContext, block->statements[i]));
    BodyNode* node = createNode(BodyNodeClass::BlockStmt, block);
    setChildren(node, statements);
    return node;
}

/// Check `statement`, and make the scope of `context` a scope that holds the variable
/// that the statement declares, when it declares one.
///
/// Returns the checked form of the statement.
///
BodyNode* Checker::checkStatementAndExtendScope(
    CheckContext& context,
    const CSTStatement* statement)
{
    // A binding statement declares a variable, and so does a binding statement with a
    // label: the statement beneath a label is a statement of the scope that the
    // labeled statement stands in. No other statement declares a variable for the
    // statements after it.
    //
    if (auto bindingStatement = as<CSTBindingStatement>(statement))
        return checkBinding(context, bindingStatement->binding, statement);
    if (auto labeledStatement = as<CSTLabeledStatement>(statement))
        return checkLabeledStatement(context, labeledStatement);
    return checkStatement(context, statement);
}

/// Check `statement`, and leave the scope of `context` as it is.
///
/// A binding statement that is checked here, with or without a label, declares a
/// variable that no later statement can name. `checkBlock` checks the statements of a
/// block with `checkStatementAndExtendScope` instead, so that such a variable is in
/// scope for the rest of the block.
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
            return checkBinding(
                bindingContext,
                static_cast<const CSTBindingStatement*>(statement)->binding,
                statement);
        }

    case CSTNodeClass::AssignmentStatement:
        return checkAssignment(
            context,
            static_cast<const CSTAssignmentStatement*>(statement)->assignment,
            statement);

    case CSTNodeClass::ExpressionStatement:
        return checkExpressionAsStatement(
            context,
            static_cast<const CSTExpressionStatement*>(statement)->expression,
            statement);

    case CSTNodeClass::IfStatement:
        return checkIf(context, static_cast<const CSTIfStatement*>(statement));

    case CSTNodeClass::WhileStatement:
        return checkWhile(context, static_cast<const CSTWhileStatement*>(statement));

    case CSTNodeClass::DoWhileStatement:
        return checkDoWhile(context, static_cast<const CSTDoWhileStatement*>(statement));

    case CSTNodeClass::CStyleForStatement:
        return checkFor(context, static_cast<const CSTCStyleForStatement*>(statement));

    case CSTNodeClass::ReturnStatement:
        return checkReturn(context, static_cast<const CSTReturnStatement*>(statement));

    // A labeled statement that is the whole body of an `if` or of a loop can hold a
    // binding statement, whose variable is in a scope that ends with the statement
    // too.
    //
    case CSTNodeClass::LabeledStatement:
        {
            CheckContext labeledContext = context;
            return checkLabeledStatement(
                labeledContext,
                static_cast<const CSTLabeledStatement*>(statement));
        }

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

/// Check `binding`, and make the scope of `context` a scope that holds the variable
/// that the binding declares. `syntaxNode` is the node that holds `binding`: a binding
/// statement, or a `for` initializer.
///
/// Returns the statement that declares the variable, which has `syntaxNode` as its
/// syntax node. For a binding whose pattern is not a name, the function returns an
/// `ErrorStmt` instead, after a report unless the parser has reported the pattern, and
/// leaves the scope of `context` as it is.
///
BodyNode* Checker::checkBinding(
    CheckContext& context,
    const CSTBinding* binding,
    const CSTNode* syntaxNode)
{
    const SyntaxTree& tree = *context.tree;

    // The parser creates a binding statement, or a `for` initializer that binds, only
    // when it has read a binding.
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
        return createErrorStmt(syntaxNode);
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
        createNode(isVar ? BodyNodeClass::LocalVar : BodyNodeClass::LocalLet, syntaxNode);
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

/// Check `assignment`. `syntaxNode` is the node that holds `assignment`: an assignment
/// statement, or an action of a `for` statement.
///
/// Returns the statement that writes to the target, which has `syntaxNode` as its
/// syntax node. For a target that has an error, or that is no place that allows
/// writing, the function returns an `ErrorStmt` instead, after a report unless the
/// target has been reported.
///
BodyNode* Checker::checkAssignment(
    const CheckContext& context,
    const CSTAssignment* assignment,
    const CSTNode* syntaxNode)
{
    // The parser creates an assignment statement, or an action that assigns, only when
    // it has read an assignment.
    //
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
        return createErrorStmt(syntaxNode);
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
        return createErrorStmt(syntaxNode);
    }

    List<const BodyNode*> children;
    children.add(target.expr);
    children.add(checkTerm(context, value, target.type));
    BodyNode* node = createNode(BodyNodeClass::Write, syntaxNode);
    setChildren(node, children);
    return node;
}

/// Check `term` as an expression that is run for what it does. `syntaxNode` is the node
/// that holds `term`: an expression statement, or an action of a `for` statement.
///
/// Returns the statement that runs the expression, which has `syntaxNode` as its
/// syntax node.
///
BodyNode* Checker::checkExpressionAsStatement(
    const CheckContext& context,
    const CSTTerm* term,
    const CSTNode* syntaxNode)
{
    // A statement runs an expression for what the expression does. A value that the
    // expression computes would be lost, so only an expression that gives nothing can
    // be a statement.
    //
    BodyNode* expr = settleTermAsValue(context, prepareTerm(context, term));
    const bool givesNothing = expr->type == m_values.getUnitType() || doesTypeHaveError(expr->type);
    if (!givesNothing)
    {
        diagnose(
            context,
            Diagnostics::ValueNotUsed{.location = getRangeOfNode(*context.tree, term)});
    }

    BodyNode* node = createNode(BodyNodeClass::ExprStmt, syntaxNode);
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
    return checkTermAsBool(context, prepareTerm(context, condition->expression));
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

/// Check `body`, the statement that the loop `loop` repeats, with the loop as a jump
/// target.
///
/// `loop` is the node of the loop, which the caller creates before its body is
/// checked, so that a `break` or a `continue` in the body can name the loop. The
/// syntax node of `loop` must be the statement of the loop, which is the statement
/// that a label of the loop stands on.
///
/// Returns the checked form of `body`.
///
BodyNode* Checker::checkBodyOfLoop(
    const CheckContext& context,
    BodyNode* loop,
    const CSTStatement* body)
{
    // Each label of the loop has a jump target already, which `checkLabeledStatement`
    // added, and which holds the statement of the loop as the statement beneath its
    // label. Those targets are the innermost ones, because the checker comes from the
    // labels to the loop without another statement between them. We give each of them
    // the loop. A loop without a label gets a target of its own.
    //
    List<JumpTarget>& targets = context.body->jumpTargetsAround;
    bool isLoopLabeled = false;
    for (Index i = targets.getCount() - 1; i >= 0; i--)
    {
        JumpTarget& target = targets[i];
        if (target.statementBeneathLabels != loop->syntaxNode)
            break;
        target.loop = loop;
        isLoopLabeled = true;
    }
    if (!isLoopLabeled)
    {
        JumpTarget target;
        target.loop = loop;
        targets.add(target);
    }

    BodyNode* node = checkStatement(context, body);

    // The loop is no target of a jump after its body. `checkLabeledStatement` removes
    // the targets that it added, so we remove only the target that we added here.
    //
    if (!isLoopLabeled)
        targets.removeLast();
    return node;
}

/// Check the labeled statement `statement`, and make the scope of `context` a scope
/// that holds the variable that the statement beneath the label declares, when it
/// declares one.
///
/// Returns the checked form of the statement beneath the label: a label has no body
/// node of its own, because a jump names the node of the loop that it leaves or
/// continues.
///
BodyNode* Checker::checkLabeledStatement(
    CheckContext& context,
    const CSTLabeledStatement* statement)
{
    // The label is in scope for the statement beneath it, and a label of an inner
    // statement hides the same label of an outer one, because a jump takes the
    // innermost target with its label. Several labels can stand on one statement, as
    // in `a: b: while (c) {}`, and each of them names that statement, so the target
    // of a label holds the statement beneath all the labels after it.
    //
    JumpTarget target;
    target.label = getSpellingOrEmpty(*context.tree, statement->label);
    target.statementBeneathLabels = getStatementBeneathLabels(statement);
    context.body->jumpTargetsAround.add(target);
    BodyNode* node = checkStatementAndExtendScope(context, statement->statement);
    context.body->jumpTargetsAround.removeLast();
    return node;
}

/// Check the `while` statement `statement`.
///
BodyNode* Checker::checkWhile(const CheckContext& context, const CSTWhileStatement* statement)
{
    BodyNode* node = createNode(BodyNodeClass::While, statement);
    List<const BodyNode*> children;
    children.add(checkCondition(context, statement->condition));
    children.add(checkBodyOfLoop(context, node, statement->body));
    setChildren(node, children);
    return node;
}

/// Check the `do`-`while` statement `statement`.
///
BodyNode* Checker::checkDoWhile(const CheckContext& context, const CSTDoWhileStatement* statement)
{
    // The source text states the body before the condition, and the node of a loop
    // holds the condition first. We check the two in the order of the source text, so
    // that their diagnostics come in that order.
    //
    BodyNode* node = createNode(BodyNodeClass::DoWhile, statement);
    BodyNode* body = checkBodyOfLoop(context, node, statement->body);

    // The condition is an expression of the type `Bool`. It stands outside the body,
    // whose variables are in scope to the end of the body only, so we check it with
    // the scope of `context`. The parser has reported a `while` clause that the source
    // text lacks.
    //
    const CSTDoWhileClause* clause = statement->whileClause;
    BodyNode* condition = nullptr;
    if (clause->hasFlag(CSTNodeFlag::IsMissing))
        condition = createErrorExpr(clause);
    else
        condition = checkTermAsBool(context, prepareTerm(context, clause->condition));

    List<const BodyNode*> children;
    children.add(condition);
    children.add(body);
    setChildren(node, children);
    return node;
}

/// Check the C-style `for` statement `statement`.
///
/// Returns the `For` of the statement, or a block that holds the statement of the
/// initializer and then the `For`, when the statement has an initializer.
///
BodyNode* Checker::checkFor(const CheckContext& context, const CSTCStyleForStatement* statement)
{
    // A variable that the initializer declares is in scope for the rest of the
    // statement, and for nothing after it. A block gives a local variable exactly that
    // scope, so the initializer and the loop are the two statements of a block of
    // their own, and the scope of this copy of the context is the scope of that block.
    //
    CheckContext loopContext = context;
    BodyNode* initializer = nullptr;
    if (statement->initializer)
        initializer = checkForInitializer(loopContext, statement->initializer);

    // A loop whose source text states no condition runs as if its condition always
    // held.
    //
    BodyNode* loop = createNode(BodyNodeClass::For, statement);
    List<const BodyNode*> children;
    if (statement->condition)
    {
        const PreparedTerm condition = prepareTerm(loopContext, statement->condition);
        children.add(checkTermAsBool(loopContext, condition));
    }
    else
    {
        children.add(createBoolConstant(statement, true));
    }

    // The step is not part of the body: a `continue` in the body runs the step before
    // the loop tests its condition again.
    //
    children.add(checkBodyOfLoop(loopContext, loop, statement->body));
    if (statement->step)
        children.add(checkForAction(loopContext, statement->step));
    setChildren(loop, children);

    if (!initializer)
        return loop;
    List<const BodyNode*> statementsOfBlock;
    statementsOfBlock.add(initializer);
    statementsOfBlock.add(loop);
    BodyNode* block = createNode(BodyNodeClass::BlockStmt, statement);
    setChildren(block, statementsOfBlock);
    return block;
}

/// Check `initializer`, the initializer of a `for` statement, and make the scope of
/// `context` a scope that holds the variable that the initializer declares, when it
/// declares one.
///
/// Returns the statement that the initializer becomes.
///
BodyNode* Checker::checkForInitializer(CheckContext& context, const CSTForInitializer* initializer)
{
    // An initializer binds a variable, or it is an action, which is what the step of a
    // `for` statement is too.
    //
    if (auto bindingInitializer = as<CSTBindingForInitializer>(initializer))
        return checkBinding(context, bindingInitializer->binding, initializer);
    auto action = as<CSTForAction>(initializer);
    SLANG_ASSERT(action);
    return checkForAction(context, action);
}

/// Check `action`, an action of a `for` statement: what an assignment statement or an
/// expression statement holds before its `;`.
///
/// Returns the statement that the action becomes.
///
BodyNode* Checker::checkForAction(const CheckContext& context, const CSTForAction* action)
{
    if (auto assignmentAction = as<CSTAssignmentForAction>(action))
        return checkAssignment(context, assignmentAction->assignment, action);
    auto expressionAction = as<CSTExpressionForAction>(action);
    SLANG_ASSERT(expressionAction);
    return checkExpressionAsStatement(context, expressionAction->expression, action);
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
    const SyntaxTree& tree = *context.tree;
    auto breakStatement = as<CSTBreakStatement>(statement);
    auto continueStatement = as<CSTContinueStatement>(statement);

    // A jump with a label leaves or continues the innermost statement around it that
    // has the label, which must be a loop. Without a label, a jump leaves or continues
    // the innermost loop around it.
    //
    const TokenIndex labelToken = breakStatement ? breakStatement->label : continueStatement->label;
    const UnownedStringSlice label = getSpellingOrEmpty(tree, labelToken);
    const JumpTarget* target = findTargetOfJump(context.body->jumpTargetsAround, label);
    if (!target)
    {
        const SourceRange rangeOfKeyword = getRangeOfToken(tree, statement->firstToken);
        if (labelToken != kNoToken)
        {
            diagnose(
                context,
                Diagnostics::JumpLabelNotFound{
                    .label = label,
                    .location = getRangeOfToken(tree, labelToken)});
        }
        else if (breakStatement)
        {
            diagnose(context, Diagnostics::BreakOutsideLoop{.stmt = rangeOfKeyword});
        }
        else
        {
            diagnose(context, Diagnostics::ContinueOutsideLoop{.stmt = rangeOfKeyword});
        }
        return createErrorStmt(statement);
    }

    // Only a target with a label can be a statement that is no loop: a jump without a
    // label takes a loop.
    //
    BodyNode* loop = target->loop;
    if (!loop)
    {
        diagnose(
            context,
            Diagnostics::JumpLabelNotOnLoop{
                .label = label,
                .location = getRangeOfToken(tree, labelToken)});
        return createErrorStmt(statement);
    }
    BodyNode* node =
        createNode(breakStatement ? BodyNodeClass::Break : BodyNodeClass::Continue, statement);
    node->target = loop;
    return node;
}

} // namespace SlangRemastered
