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
// A `break` or a `continue` finds the statement that it leaves or continues through
// the jump targets of the body context: the loops, the `switch` statements and the
// statements with labels around the statement that the checker is at, from the
// outermost. The list holds exactly those statements, because each function that
// checks one of them adds a target before it checks the statements beneath, and
// removes the target afterward: `checkLabeledStatement` for a label, and a
// `JumpTargetScope` for a loop or a `switch` statement without a label. A loop or a
// `switch` statement with labels has the targets of its labels and no other, and the
// `JumpTargetScope` gives each of them the node of the statement. `checkJump` takes
// the innermost target that has the label of the jump, or, for a jump without a
// label, the innermost target of a kind that the jump allows: a loop or a `switch`
// statement for a `break`, and a loop for a `continue`. It reports a jump that finds
// no target, or whose label names a target of the wrong kind. Each function that
// checks a loop or a `switch` statement creates the node of the statement before it
// checks what is beneath, so that a jump there can refer to the node.
//
// A deferred statement, which is the statement that a `defer` statement defers, runs
// while control is leaving a scope, so control cannot leave it by a jump: a jump in it
// cannot take a target around the `defer` statement. The body context holds how many
// of the jump targets stand around the innermost `defer` statement, and `checkJump`
// reports a jump that takes one of those.
//
// A thrown error, which a `throw` or the call of a `try` gives rise to, leaves the
// statements around it as a jump does, and goes to a `catch` clause of a `do`-`catch`
// statement or to the caller. The body context therefore holds, for each `do`-`catch`
// statement whose `do` statement holds the statement that the checker is at, the thrown
// errors that the clauses of that statement take. `checkDoCatch` adds its entry to that
// list only while it checks the `do` statement, because the clauses take no thrown
// error of their own statements. A thrown error cannot leave a deferred statement
// either, so the body context also holds how many of the entries are for statements
// around the innermost `defer` statement, and `checkDestinationOfThrownError`, which
// `slang-remastered-term-preparation.cpp` defines, looks for a clause among the other
// entries alone.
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

/// Does the kind of a jump allow the jump target `target`: can a `continue` continue
/// the statement, when `isContinue` holds, and can a `break` leave it otherwise?
///
/// A `break` leaves a loop or a `switch` statement, and a `continue` continues a loop.
///
bool doesKindOfJumpAllowTarget(const JumpTarget& target, bool isContinue)
{
    if (!target.loopOrSwitch)
        return false;
    if (!isContinue)
        return true;
    return isNodeOfClass(target.loopOrSwitch, BodyNodeClass::Loop);
}

/// Find, among `targets`, the target that a jump names: the innermost statement with
/// the label `label`, or, for a jump without a label, for which `label` is empty, the
/// innermost statement of a kind that the jump allows. The jump is a `continue` when
/// `isContinue` holds, and a `break` otherwise. `targets` lists the targets from the
/// outermost.
///
/// Returns the index of that target in `targets`, or -1 when `targets` holds no such
/// target. The function does not ask whether a `defer` statement stands between the
/// jump and the target.
///
Index findTargetOfJump(const List<JumpTarget>& targets, UnownedStringSlice label, bool isContinue)
{
    for (Index i = targets.getCount() - 1; i >= 0; i--)
    {
        // A jump that states a label goes to the statement with that label, and a jump
        // without a label goes to a statement of a kind that the jump allows.
        //
        const JumpTarget& target = targets[i];
        if (label.getLength() != 0)
        {
            if (target.label == label)
                return i;
            continue;
        }
        if (doesKindOfJumpAllowTarget(target, isContinue))
            return i;
    }
    return -1;
}

/// The forms that the parameters of a `catch` clause can have.
///
enum class FormOfCatchClause : uint8_t
{
    /// The clause declares no parameter: it has no parameters clause, or an empty one.
    ///
    NoParameter,

    /// The clause declares one parameter, which is a plain parameter.
    ///
    OnePlainParameter,

    /// The clause has any other form, which the checker does not support yet.
    ///
    NotSupported,
};

/// Is `parameter` a *plain parameter*: one that states a name and a type, and neither
/// an external label, nor a passing mode, nor a default value?
///
bool isPlainParameter(const CSTParameterDeclaration* parameter)
{
    if (parameter->externalLabel != kNoToken)
        return false;
    if (parameter->defaultValue)
        return false;
    const CSTTerm* typeTerm = getTypeTermOrNull(parameter->typeAscription);
    if (!typeTerm)
        return true;
    return !is<CSTPassingModeTerm>(typeTerm);
}

/// Get the form of the parameters of the `catch` clause `clause`.
///
FormOfCatchClause getFormOfCatchClause(const CSTCatchClause* clause)
{
    if (!clause->parameters)
        return FormOfCatchClause::NoParameter;
    const auto& parameters = clause->parameters->parameters;
    if (parameters.getCount() == 0)
        return FormOfCatchClause::NoParameter;
    if (parameters.getCount() != 1)
        return FormOfCatchClause::NotSupported;
    if (!isPlainParameter(parameters[0]))
        return FormOfCatchClause::NotSupported;
    return FormOfCatchClause::OnePlainParameter;
}

/// Is the callable of `binding` a member of an interface, and called on an instance?
///
bool isMemberOfInterfaceCalledOnInstance(const DeclBinding* binding)
{
    // The binding of a callable has a scope, because only the binding of a module has
    // none.
    //
    if (binding->scope->owner->contentClass != DeclContentClass::Interface)
        return false;
    return getInstanceSourceOfCallable(binding) == InstanceSource::Receiver;
}

} // namespace

bool isEnumType(const Value* type)
{
    if (!isValueOfClass(type, ValueClass::Path))
        return false;
    return getLeafContent(getBindingOfPath(type))->contentClass == DeclContentClass::Enum;
}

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

    // The body of a function of an interface is what a type that conforms to the
    // interface uses when it declares no function of its own for the requirement.
    // The body of a function that is called on an instance works on an instance of
    // the conforming type. An expression cannot name a requirement of the interface
    // by its name alone yet, and a nominal type cannot use such a body in place of a
    // function of its own yet, so we report the body, and give the function no
    // checked body.
    //
    if (isMemberOfInterfaceCalledOnInstance(binding))
    {
        diagnoseNotSupportedYet(
            context,
            "the body of a function of an interface that is called on an instance",
            getRangeToReport(binding));
        return result;
    }

    // A `return` statement of the body returns a value of the result type of the
    // function, unless the callable is a constructor.
    //
    const Value* funcType = requireFact(&run, Analysis::Signature, binding).value;
    const Value* resultTypeOfFunction = getResultTypeOfFuncType(funcType);
    body.resultType = resultTypeOfFunction;
    body.errorType = getErrorTypeOfFuncType(funcType);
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
    // function type gives. A function that takes the place of the instance, as one that
    // states `[mutating]` does, can do anything with the instance.
    //
    case InstanceSource::Receiver:
        body.typeOfThis = getTypeOfInstanceParamOfFuncType(funcType, binding);
        body.accessesOfThis = Access::Read;
        if (doesPassingModeTakePlace(getPassingModeOfInstanceOfFunction(binding)))
            body.accessesOfThis = Access::Everything;
        break;
    }

    // A diagnostic has reported an instance whose type has an error. A body with such
    // an instance has no checked body: each use of `this` and of a field in it would
    // otherwise get a report for that one mistake.
    //
    if (body.typeOfThis)
    {
        if (doesValueHaveError(body.typeOfThis))
            return result;
    }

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
        result.node = checkPreparedTerm(context, prepared, type);
    }
    else
    {
        result.node = settleTermAsProperValue(context, prepared);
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
    return checkStatementsOfBlock(context, block->statements, block);
}

/// Check `statements` as the statements of one block, and return the `BlockStmt` of
/// the block, which has `syntaxNode` as its syntax node.
///
/// A variable that one of the statements declares is in scope for the statements
/// after it, and for nothing after the block.
///
BodyNode* Checker::checkStatementsOfBlock(
    const CheckContext& context,
    const CSTList<CSTStatement>& statements,
    const CSTNode* syntaxNode)
{
    // A statement that declares a variable replaces the scope of this copy of the
    // context, and leaves the scope of `context` as it is.
    //
    CheckContext blockContext = context;
    List<const BodyNode*> checkedStatements;
    for (Index i = 0; i < statements.getCount(); i++)
        checkedStatements.add(checkStatementAndExtendScope(blockContext, statements[i]));
    BodyNode* node = createNode(BodyNodeClass::BlockStmt, syntaxNode);
    setChildren(node, checkedStatements);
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
/// variable that no later statement can name. `checkStatementsOfBlock` checks the
/// statements of a block, and those of a case of a `switch` statement, with
/// `checkStatementAndExtendScope` instead, so that such a variable is in scope for
/// the statements after it.
///
BodyNode* Checker::checkStatement(const CheckContext& context, const CSTStatement* statement)
{
    switch (statement->nodeClass)
    {
    case CSTNodeClass::BlockStatement:
        return checkBlock(context, static_cast<const CSTBlockStatement*>(statement));

    // A binding statement that no block holds is the whole of a part of another
    // statement, such as a branch of an `if` or the body of a loop. It declares a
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

    case CSTNodeClass::ForInStatement:
        return checkForIn(context, static_cast<const CSTForInStatement*>(statement));

    case CSTNodeClass::SwitchStatement:
        return checkSwitch(context, static_cast<const CSTSwitchStatement*>(statement));

    // The parser has reported a `case` or a `default` label that does not stand
    // directly in the body of a `switch` statement.
    //
    case CSTNodeClass::SwitchLabelStatement:
        return createErrorStmt(statement);

    case CSTNodeClass::ReturnStatement:
        return checkReturn(context, static_cast<const CSTReturnStatement*>(statement));

    // A labeled statement in such a position can hold a binding statement, whose
    // variable is in a scope that ends with the statement too.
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

    // A `discard` statement ends the run of a fragment shader. Nothing tells the
    // checker yet which code can run in a fragment shader, so it takes the statement
    // wherever it stands.
    //
    case CSTNodeClass::DiscardStatement:
        return createNode(BodyNodeClass::Discard, statement);

    case CSTNodeClass::DeferStatement:
        return checkDefer(context, static_cast<const CSTDeferStatement*>(statement));

    case CSTNodeClass::DoCatchStatement:
        return checkDoCatch(context, static_cast<const CSTDoCatchStatement*>(statement));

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
        type = checkAndGetValueOfProperTypeTerm(context, pattern->typeAscription->type);
    BodyNode* initialValue = nullptr;
    if (binding->initialValue)
    {
        const PreparedTerm prepared = prepareTerm(context, binding->initialValue->value);
        if (type)
            initialValue = checkPreparedTerm(context, prepared, type);
        else
            initialValue = settleTermAsProperValue(context, prepared);
    }
    if (!type)
    {
        if (initialValue)
            type = initialValue->classifier;
    }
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
    node->binding = createLocalVariable(context, pattern, pattern->name, type, accesses);
    node->classifier = type;
    if (initialValue)
        setChild(node, initialValue);
    return node;
}

/// Create the local variable that `syntaxNode` declares with the name at `nameToken`,
/// with the type `type` and the accesses `accesses`, and make the scope of `context` a
/// scope that holds the variable. `syntaxNode` is the pattern of a binding, or the
/// parameter of a `catch` clause.
///
/// Returns the binding of the variable. The code that `context` checks must be the
/// body of a callable.
///
const DeclBinding* Checker::createLocalVariable(
    CheckContext& context,
    const CSTNode* syntaxNode,
    TokenIndex nameToken,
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
    localBinding->syntaxNode = syntaxNode;
    localBinding->content = localContent;

    const DeclBinding* const bindingOfScope = localBinding;
    const ConstArrayView<const DeclBinding*> bindingsOfScope =
        makeConstArrayView(m_compileScope.arena.allocateAndCopyArray(&bindingOfScope, 1), 1);
    localScope->parent = context.scope;
    localScope->owner = callable;
    localScope->bindings = bindingsOfScope;

    // The name `_` declares a variable without a name, which no lookup finds.
    //
    const UnownedStringSlice name = getSpellingOrEmpty(*context.tree, nameToken);
    if (name != UnownedStringSlice("_"))
    {
        localBinding->name = name;
        localBinding->nameToken = nameToken;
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

/// Does `checkedTerm` denote a place that allows writing?
///
static bool doesTermDenotePlaceThatAllowsWriting(const BodyNode* checkedTerm)
{
    // Only a place has accesses, so a term that denotes no place, such as a value,
    // allows no writing.
    //
    return (checkedTerm->accesses & Access::Write) != 0;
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
    // place holds. A target whose type has an error has a mistake that a diagnostic has
    // reported, as every error term has, so such a target gets no report about what it
    // denotes. The value is checked against that type even then, so that a mistake
    // inside the value is reported.
    //
    BodyNode* target = settleTerm(context, prepareTerm(context, assignment->target));
    const PreparedTerm value = prepareTerm(context, assignment->value);
    if (doesValueHaveError(target->classifier))
    {
        checkPreparedTerm(context, value, target->classifier);
        return createErrorStmt(syntaxNode);
    }
    if (!doesTermDenotePlaceThatAllowsWriting(target))
    {
        diagnose(
            context,
            Diagnostics::AssignNonLvalue{
                .expr = getRangeOfNode(*context.tree, assignment->target)});
        settleTermAsProperValue(context, value);
        return createErrorStmt(syntaxNode);
    }

    List<const BodyNode*> children;
    children.add(target);
    children.add(checkPreparedTerm(context, value, target->classifier));
    BodyNode* node = createNode(BodyNodeClass::Write, syntaxNode);
    setChildren(node, children);
    return node;
}

/// Can a statement drop the value of the expression `expr`, which the statement runs
/// for what the expression does?
///
/// A statement can drop a value of the type `()`, which says nothing, and the result of
/// a call of a function that states the attribute `[DiscardableResult]`, with or
/// without a `try` before the call. An application of an operator is a call of the
/// function of the operator. A value of any other expression would be lost without the
/// code saying so.
///
/// The answer is also true for an expression whose type has an error, so that such an
/// expression gets no second report.
///
bool Checker::canStatementDropValueOf(const BodyNode* expr)
{
    if (expr->classifier == m_values.getUnitType())
        return true;

    // A diagnostic has reported an expression whose type has an error, and the
    // statement gets no report of its own.
    //
    if (doesValueHaveError(expr->classifier))
        return true;

    // A `Try` holds the call that it is applied to.
    //
    const BodyNode* call = expr;
    if (call->nodeClass == BodyNodeClass::Try)
        call = call->children[0];
    if (call->nodeClass != BodyNodeClass::Call)
        return false;

    // The callee of every `Call` that the checker makes holds the path to a function,
    // because the checker does not handle a call of a value of a function type yet.
    //
    const BodyNode* callee = call->children[0];
    SLANG_ASSERT(callee->value);
    SLANG_ASSERT(isValueOfClass(callee->value, ValueClass::Path));
    return doesFunctionStateDiscardableResult(getBindingOfPath(callee->value));
}

/// Check `term`, which stands where a statement runs an expression for what it does.
/// `syntaxNode` is the node that holds `term`: an expression statement, or an action of
/// a `for` statement.
///
/// Returns the statement that runs the expression, which has `syntaxNode` as its
/// syntax node. For a `throw` term, which is no expression, the function returns what
/// `checkThrow` returns: the `Throw` of the thrown error, or an `ErrorStmt`.
///
BodyNode* Checker::checkExpressionAsStatement(
    const CheckContext& context,
    const CSTTerm* term,
    const CSTNode* syntaxNode)
{
    // A `throw` term gives no value, and its statement is a `Throw`, and no
    // `ExprStmt`.
    //
    if (auto throwTerm = as<CSTThrowTerm>(term))
        return checkThrow(context, throwTerm, syntaxNode);

    // A statement runs an expression for what the expression does, and we report an
    // expression whose value the statement would lose without the code saying so.
    //
    BodyNode* expr = settleTermAsProperValue(context, prepareTerm(context, term));
    if (!canStatementDropValueOf(expr))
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
/// checked, so that a `break` or a `continue` in the body can refer to the loop. The
/// syntax node of `loop` must be the statement of the loop, as a `JumpTargetScope`
/// requires.
///
/// Returns the checked form of `body`.
///
BodyNode* Checker::checkBodyOfLoop(
    const CheckContext& context,
    BodyNode* loop,
    const CSTStatement* body)
{
    JumpTargetScope loopAsJumpTarget(*context.body, loop);
    return checkStatement(context, body);
}

JumpTargetScope::JumpTargetScope(BodyContext& body, BodyNode* loopOrSwitch)
    : m_body(body)
{
    // Each label of the statement has a jump target already, which
    // `checkLabeledStatement` added, and which holds the statement as the statement
    // beneath its label. Those targets are the innermost ones, because the checker
    // comes from the labels to the statement without another statement between them.
    // We give each of them the node. A statement without a label gets a target of its
    // own.
    //
    List<JumpTarget>& targets = m_body.jumpTargetsAround;
    bool isStatementLabeled = false;
    for (Index i = targets.getCount() - 1; i >= 0; i--)
    {
        JumpTarget& target = targets[i];
        if (target.statementBeneathLabels != loopOrSwitch->syntaxNode)
            break;
        target.loopOrSwitch = loopOrSwitch;
        isStatementLabeled = true;
    }
    if (isStatementLabeled)
        return;

    JumpTarget target;
    target.loopOrSwitch = loopOrSwitch;
    targets.add(target);
    m_didAddTarget = true;
}

JumpTargetScope::~JumpTargetScope()
{
    // `checkLabeledStatement` removes the targets that it added, so we remove only a
    // target that the constructor added.
    //
    if (m_didAddTarget)
        m_body.jumpTargetsAround.removeLast();
}

bool Checker::doesLanguageAllowTypeOfSubjectOfSwitch(const Value* type)
{
    // The language allows a subject of an integer type or of an enum.
    //
    if (isIntegerType(type))
        return true;
    return isEnumType(type);
}

const Value* Checker::checkTypeOfSubjectOfSwitch(
    const CheckContext& context,
    const CSTSwitchStatement* statement,
    const Value* type)
{
    // A diagnostic has reported a type with an error, and we cannot tell which type was
    // meant.
    //
    if (doesValueHaveError(type))
        return type;
    if (doesLanguageAllowTypeOfSubjectOfSwitch(type))
        return type;

    StringBuilder typeText;
    appendValue(typeText, type);
    diagnose(
        context,
        Diagnostics::SwitchConditionNotInteger{
            .type = typeText.produceString(),
            .expr = getRangeOfNode(*context.tree, statement->subject)});
    return m_values.getErrorValue();
}

/// Check the `switch` statement `statement`.
///
BodyNode* Checker::checkSwitch(const CheckContext& context, const CSTSwitchStatement* statement)
{
    BodyNode* node = createNode(BodyNodeClass::Switch, statement);
    List<const BodyNode*> children;

    // A case states constants of the type of the subject, which is the type of the
    // element for a subject that is a parameter group. After a report of a subject
    // whose type the language does not allow, the cases are checked as the cases of a
    // subject whose type has an error.
    //
    BodyNode* subject = settleTermAsProperValueInsideParameterGroups(
        context,
        prepareTerm(context, statement->subject));
    const Value* typeOfSubject =
        checkTypeOfSubjectOfSwitch(context, statement, subject->classifier);
    children.add(subject);

    // A `break` in a case leaves the statement, so the statement is a jump target for
    // its cases.
    //
    LabelsOfSwitch labelsSoFar;
    {
        JumpTargetScope switchAsJumpTarget(*context.body, node);
        for (Index i = 0; i < statement->cases.getCount(); i++)
        {
            children.add(checkSwitchCase(context, statement->cases[i], typeOfSubject, labelsSoFar));
        }
    }

    setChildren(node, children);
    return node;
}

/// Check `switchCase`, a case of a `switch` statement whose subject has the type
/// `typeOfSubject`. `labelsSoFar` holds what the cases before it have stated, and the
/// function adds what this case states.
///
/// Returns the `SwitchCase` of the case.
///
BodyNode* Checker::checkSwitchCase(
    const CheckContext& context,
    const CSTSwitchCase* switchCase,
    const Value* typeOfSubject,
    LabelsOfSwitch& labelsSoFar)
{
    // A case runs when the subject has the value of one of its `case` labels, and a
    // case with the label `default` runs when no case has the value of the subject.
    // One `switch` statement has at most one `default` label.
    //
    List<const BodyNode*> valueNodes;
    bool isDefault = false;
    for (Index i = 0; i < switchCase->labels.getCount(); i++)
    {
        const CSTSwitchLabel* label = switchCase->labels[i];
        if (auto caseLabel = as<CSTCaseLabel>(label))
        {
            valueNodes.add(checkValueOfCaseLabel(context, caseLabel, typeOfSubject, labelsSoFar));
            continue;
        }
        auto defaultLabel = as<CSTDefaultLabel>(label);
        SLANG_ASSERT(defaultLabel);

        // A `default` label that follows another `default` label of its `switch`
        // statement is a mistake that we report. Such a label stands in its case as a
        // value with an error, so that the `Switch` keeps a single case without
        // values.
        //
        if (labelsSoFar.hasDefault)
        {
            diagnose(
                context,
                Diagnostics::SwitchMultipleDefault{
                    .stmt = getRangeOfToken(*context.tree, defaultLabel->defaultKeyword)});
            valueNodes.add(createErrorExpr(defaultLabel));
            continue;
        }
        labelsSoFar.hasDefault = true;
        isDefault = true;
    }

    // The parser keeps the statements that stand before the first label of a `switch`
    // statement in a case without a label, and has reported them. Such a case is not
    // the case of a `default` label, so it gets a value with an error.
    //
    if (switchCase->labels.getCount() == 0)
        valueNodes.add(createErrorExpr(switchCase));

    // The statements of a case are the statements of a block of their own, so a
    // variable that one of them declares is in scope to the end of the case.
    //
    BodyNode* block = checkStatementsOfBlock(context, switchCase->statements, switchCase);

    // A `SwitchCase` without values is the case of the label `default`. The values
    // that stand beside that label change nothing about when the case runs, so the
    // node leaves them out.
    //
    List<const BodyNode*> children;
    if (!isDefault)
        children = valueNodes;
    children.add(block);
    BodyNode* node = createNode(BodyNodeClass::SwitchCase, switchCase);
    setChildren(node, children);
    return node;
}

/// Is the compile-time value `value` a constant of the declaration around it: a
/// constant of the value table or an enum case, and no value that depends on a generic
/// value parameter?
///
static bool isConstantOfDeclaration(const Value* value)
{
    // Of the compile-time values, a path is an enum case or a generic value parameter,
    // and a stuck call waits for the argument of a generic value parameter.
    //
    if (isValueOfClass(value, ValueClass::CallValue))
        return false;
    if (!isValueOfClass(value, ValueClass::Path))
        return true;
    return EnumCaseDeclContent::contains(value);
}

/// Check the value of `label`, a `case` label of a `switch` statement whose subject
/// has the type `typeOfSubject`. `labelsSoFar` holds the values that the labels before
/// it have stated, and the function adds the value of this label.
///
/// Returns the constant that the label states, or an `ErrorExpr`, after a report,
/// when the label states none that the checker can use, or one that a label before it
/// has stated.
///
BodyNode* Checker::checkValueOfCaseLabel(
    const CheckContext& context,
    const CSTCaseLabel* label,
    const Value* typeOfSubject,
    LabelsOfSwitch& labelsSoFar)
{
    // The parser gives a `case` label that states nothing a pattern without tokens,
    // and has reported the label.
    //
    if (label->pattern->isEmpty())
        return createErrorExpr(label->pattern);

    // The language lets a `case` label state a pattern, of which we handle the pattern
    // that is an expression.
    //
    const SourceRange range = getRangeOfNode(*context.tree, label->pattern);
    auto pattern = as<CSTExpressionMatchingPattern>(label->pattern);
    if (!pattern)
    {
        diagnoseNotSupportedYet(context, "a `case` label whose pattern is no expression", range);
        return createErrorExpr(label->pattern);
    }

    // The value of a label has the type of the subject.
    //
    BodyNode* valueNode = checkTerm(context, pattern->expression, typeOfSubject);

    // A diagnostic has reported a subject whose type has an error. We do not know which
    // type the value of the label was meant to have, so we neither evaluate the label
    // nor compare it with the labels before it.
    //
    if (doesValueHaveError(typeOfSubject))
        return createErrorExpr(label->pattern);

    // The language requires the value of a label by the rate `Link`. The value is the
    // error value when a diagnostic has reported why the label has no such value.
    //
    const Value* constant = getValueOfTerm(context, valueNode, Rate::Link);
    if (isErrorValue(constant))
        return createErrorExpr(label->pattern);

    // A compile-time value that mentions a generic value parameter differs from one
    // use of the generic declaration to the next, so it is no constant of the
    // declaration, and the check of the labels of the statement against each other
    // needs constants.
    //
    if (!isConstantOfDeclaration(constant))
    {
        diagnoseNotSupportedYet(
            context,
            "a `case` label whose value depends on a generic value parameter",
            range);
        return createErrorExpr(label->pattern);
    }

    // The case holds its value as a constant expression. The checked expression is
    // one already when it is a literal or names an enum case, and any other expression
    // gives way to an expression that holds the constant.
    //
    if (!isConstantExpr(valueNode))
    {
        BodyNode* constantNode = createNode(BodyNodeClass::ValueExpr, pattern->expression);
        constantNode->value = constant;
        constantNode->classifier = valueNode->classifier;
        valueNode = constantNode;
    }

    // The value table holds one object for each value, so two labels state the same
    // constant exactly when their constants are the same object.
    //
    if (labelsSoFar.values.contains(constant))
    {
        diagnose(context, Diagnostics::SwitchDuplicateCases{.stmt = range});
        return createErrorExpr(label->pattern);
    }
    labelsSoFar.values.add(constant);
    return valueNode;
}

/// Check the labeled statement `statement`, and make the scope of `context` a scope
/// that holds the variable that the statement beneath the label declares, when it
/// declares one.
///
/// Returns the checked form of the statement beneath the label: a label has no body
/// node of its own, because a jump refers to the node of the loop or of the `Switch`
/// that it leaves or continues.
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

/// Are `first` and `second` two different types, neither of which has an error?
///
static bool areTypesKnownToDiffer(const Value* first, const Value* second)
{
    // A diagnostic has reported a type with an error, and we cannot tell which type was
    // meant, so we cannot tell whether the two types differ.
    //
    if (doesValueHaveError(first))
        return false;
    if (doesValueHaveError(second))
        return false;
    return first != second;
}

/// Check the `for`-`in` statement `statement`.
///
/// Returns the `ForIn` of the statement. For a statement that has no `ForIn`, the
/// function returns an `ErrorStmt` instead, after a report unless what is wrong has
/// been reported. A statement has no `ForIn` in these cases:
///
/// - Its pattern is not a name. The function then does not check the body, in which
///   the names of the pattern would be undefined.
/// - Its sequence is neither an array nor a parameter group that holds one, or has an
///   error.
/// - Its pattern states another type than the element type of the sequence.
///
BodyNode* Checker::checkForIn(const CheckContext& context, const CSTForInStatement* statement)
{
    const SyntaxTree& tree = *context.tree;

    // The statement runs its body once for each element of its sequence, in order.
    // The program computes the sequence once, before the first run of the body, so
    // the sequence is a value, and the variable of the statement is not in scope in
    // it. When the term of the sequence is a parameter group, the statement goes over
    // the element of the group. The parser has reported an `in` clause that the source
    // text lacks.
    //
    const CSTInClause* inClause = statement->inClause;
    BodyNode* sequence = nullptr;
    if (inClause->hasFlag(CSTNodeFlag::IsMissing))
        sequence = createErrorExpr(inClause);
    else
        sequence = settleTermAsProperValueInsideParameterGroups(
            context,
            prepareTerm(context, inClause->sequence));
    const Value* elementType = getElementTypeOfSequence(context, sequence);

    // The pattern declares the variable that holds the element of each run. A
    // pattern that takes a value apart declares several variables, which we do not
    // handle yet, and the parser has reported an erroneous pattern.
    //
    auto pattern = as<CSTNameBindingPattern>(statement->pattern);
    if (!pattern)
    {
        if (!is<CSTErrorBindingPattern>(statement->pattern))
        {
            diagnoseNotSupportedYet(
                context,
                "a pattern that is not a name",
                getRangeOfNode(tree, statement->pattern));
        }
        return createErrorStmt(statement);
    }

    // A pattern can state the type of the variable. The variable holds each element of
    // the sequence as it is, and a `ForIn` has no expression that converts an element,
    // so that type has to be the element type.
    //
    const Value* typeOfVariable = elementType;
    bool doesStatedTypeFit = true;
    if (pattern->typeAscription)
    {
        typeOfVariable = checkAndGetValueOfProperTypeTerm(context, pattern->typeAscription->type);
        if (areTypesKnownToDiffer(typeOfVariable, elementType))
        {
            StringBuilder expectedText;
            appendValue(expectedText, typeOfVariable);
            StringBuilder actualText;
            appendValue(actualText, elementType);
            diagnose(
                context,
                Diagnostics::TypeMismatch{
                    .expectedType = expectedText.produceString(),
                    .actualType = actualText.produceString(),
                    .expr = getRangeOfNode(tree, inClause->sequence)});
            doesStatedTypeFit = false;
        }
    }

    // The variable is in scope in the body, and nowhere else. The program cannot
    // change it: each run of the body gets a variable of its own, which holds one
    // element. We check the body whatever is wrong with the rest of the statement,
    // with a variable of the type that we have for it, so that a mistake in the body
    // is reported together with the mistakes around it.
    //
    BodyNode* node = createNode(BodyNodeClass::ForIn, statement);
    CheckContext bodyContext = context;
    node->binding = createLocalVariable(
        bodyContext,
        pattern,
        pattern->name,
        typeOfVariable,
        AccessSet(Access::Read));
    node->classifier = typeOfVariable;
    BodyNode* body = checkBodyOfLoop(bodyContext, node, statement->body);

    // A `ForIn` holds an array as its sequence and a variable of the element type of
    // that array. A statement with a mistake has neither, and we have reported the
    // mistake.
    //
    if (doesValueHaveError(elementType))
        return createErrorStmt(statement);
    if (!doesStatedTypeFit)
        return createErrorStmt(statement);
    if (doesValueHaveError(typeOfVariable))
        return createErrorStmt(statement);
    List<const BodyNode*> children;
    children.add(sequence);
    children.add(body);
    setChildren(node, children);
    return node;
}

/// Get the type of the elements that a `for`-`in` statement visits in `sequence`,
/// the checked sequence of the statement.
///
/// The only sequence that the checker handles yet is an array, whose elements have
/// its element type. Returns the error value for any other sequence, after a report
/// unless the sequence has an error.
///
const Value* Checker::getElementTypeOfSequence(
    const CheckContext& context,
    const BodyNode* sequence)
{
    if (doesValueHaveError(sequence->classifier))
        return m_values.getErrorValue();
    if (isArrayType(sequence->classifier))
        return getElementTypeOfArrayType(sequence->classifier);
    diagnoseNotSupportedYet(
        context,
        "a `for`-`in` statement whose sequence is no array",
        getRangeOfNode(*context.tree, sequence->syntaxNode));
    return m_values.getErrorValue();
}

/// Check the `defer` statement `statement`.
///
BodyNode* Checker::checkDefer(const CheckContext& context, const CSTDeferStatement* statement)
{
    // Once control has passed a `defer` statement, the program runs the deferred
    // statement when control leaves the scope that the `defer` statement stands in,
    // however control leaves that scope, and control then goes on as it was going.
    // Control therefore cannot jump or return out of a deferred statement: a jump in
    // it cannot take a jump target around the `defer` statement, and no `return` can
    // stand in it. A thrown error cannot leave a deferred statement either: only a
    // `catch` clause in the deferred statement can take one that arises there. While we
    // check the deferred statement, the body context holds the `defer` statement as
    // the innermost one, with the jump targets and the `do`-`catch` statements
    // around it.
    //
    BodyContext& body = *context.body;
    const InnermostDefer outerDefer = body.innermostDefer;
    body.innermostDefer.exists = true;
    body.innermostDefer.countOfJumpTargetsAround = body.jumpTargetsAround.getCount();
    body.innermostDefer.countOfDoCatchesAround = body.doCatchesAround.getCount();
    BodyNode* deferredStatement = checkStatement(context, statement->body);
    body.innermostDefer = outerDefer;

    BodyNode* node = createNode(BodyNodeClass::Defer, statement);
    setChild(node, deferredStatement);
    return node;
}

/// Check the `throw` term `term` as a statement. `syntaxNode` is the node that holds
/// `term`: an expression statement, or an action of a `for` statement.
///
/// Returns the `Throw` of the thrown error, which has `syntaxNode` as its syntax node,
/// or an `ErrorStmt`, after a report, when the thrown error has nowhere to go.
///
BodyNode* Checker::checkThrow(
    const CheckContext& context,
    const CSTThrowTerm* term,
    const CSTNode* syntaxNode)
{
    // The thrown error is the value of the operand, whatever its type is: that type
    // decides where the thrown error goes. The thrown error of an operand that is a
    // parameter group is the element of the group.
    //
    BodyNode* thrownError =
        settleTermAsProperValueInsideParameterGroups(context, prepareTerm(context, term->operand));
    const SourceRange range = getRangeOfToken(*context.tree, term->throwKeyword);
    const bool hasDestination = checkDestinationOfThrownError(
        context,
        thrownError->classifier,
        OriginOfThrownError::Throw,
        range);
    if (!hasDestination)
        return createErrorStmt(syntaxNode);

    BodyNode* node = createNode(BodyNodeClass::Throw, syntaxNode);
    setChild(node, thrownError);
    return node;
}

/// Check the `do`-`catch` statement `statement`.
///
BodyNode* Checker::checkDoCatch(const CheckContext& context, const CSTDoCatchStatement* statement)
{
    // The clauses say which thrown errors of the `do` statement the `do`-`catch`
    // statement takes, so we find the thrown errors that each clause takes before we
    // check the `do` statement.
    //
    ThrownErrorsThatDoCatchTakes thrownErrorsTaken;
    List<const Value*> typesOfThrownErrors;
    const auto& clauses = statement->catchClauses;
    for (Index i = 0; i < clauses.getCount(); i++)
    {
        // A clause without a parameter takes the thrown errors of every type. We let
        // a clause whose type has an error take them as well: a diagnostic has
        // reported the clause, and a thrown error that the clause was meant to take
        // would otherwise get a report of its own.
        //
        const Value* typeOfThrownErrors = checkParametersOfCatchClause(context, clauses[i]);
        typesOfThrownErrors.add(typeOfThrownErrors);
        if (!typeOfThrownErrors)
            thrownErrorsTaken.takesEveryType = true;
        else if (doesValueHaveError(typeOfThrownErrors))
            thrownErrorsTaken.takesEveryType = true;
        else
            thrownErrorsTaken.types.add(typeOfThrownErrors);
    }

    // The clauses take the thrown errors of the `do` statement alone: one that arises
    // in the statement of a clause goes on to the statements around the `do`-`catch`
    // statement.
    //
    BodyContext& body = *context.body;
    body.doCatchesAround.add(thrownErrorsTaken);
    BodyNode* doStatement = checkStatement(context, statement->body);
    body.doCatchesAround.removeLast();

    List<const BodyNode*> children;
    children.add(doStatement);
    for (Index i = 0; i < clauses.getCount(); i++)
        children.add(checkCatchClause(context, clauses[i], typesOfThrownErrors[i]));

    BodyNode* node = createNode(BodyNodeClass::DoCatch, statement);
    setChildren(node, children);
    return node;
}

/// Check the parameters of the `catch` clause `clause`, and get the type of the thrown
/// errors that the clause takes.
///
/// Returns null for a clause without a parameter, which takes the thrown errors of
/// every type. Returns a type that has an error in two cases: for a clause of a form
/// that the checker does not support yet, after a report, and for a parameter whose
/// type has an error, which a diagnostic has reported.
///
const Value* Checker::checkParametersOfCatchClause(
    const CheckContext& context,
    const CSTCatchClause* clause)
{
    switch (getFormOfCatchClause(clause))
    {
    case FormOfCatchClause::NoParameter:
        return nullptr;

    // The parser has reported a parameter that lacks its type, and such a parameter
    // has no type term.
    //
    case FormOfCatchClause::OnePlainParameter:
        {
            const CSTParameterDeclaration* parameter = clause->parameters->parameters[0];
            return checkOptionalTypeTerm(context, getTypeTermOrNull(parameter->typeAscription));
        }

    // The grammar gives a `catch` clause the parameters clause of a function, and the
    // specification does not say yet what a second parameter, an external label, a
    // passing mode or a default value means in a clause. Such a clause is therefore
    // no mistake that we could name, and we report it as not supported.
    //
    case FormOfCatchClause::NotSupported:
        diagnoseNotSupportedYet(
            context,
            "a 'catch' clause with parameters other than one parameter that states a name "
            "and a type alone",
            getRangeOfNode(*context.tree, clause->parameters));
        return m_values.getErrorValue();
    }
    SLANG_UNREACHABLE("a form of `catch` clause that the checker does not know");
}

/// Check the `catch` clause `clause`, which takes thrown errors of the type
/// `typeOfThrownErrors`, as `checkParametersOfCatchClause` gives it for the clause.
///
BodyNode* Checker::checkCatchClause(
    const CheckContext& context,
    const CSTCatchClause* clause,
    const Value* typeOfThrownErrors)
{
    BodyNode* node = createNode(BodyNodeClass::CatchClause, clause);
    switch (getFormOfCatchClause(clause))
    {
    case FormOfCatchClause::NoParameter:
        setChild(node, checkStatement(context, clause->body));
        return node;

    // The parameter declares a variable that holds the thrown error, which the
    // statement of the clause can read. A parameter whose type has an error declares
    // the variable all the same, so that a use of it gets no report of its own.
    //
    case FormOfCatchClause::OnePlainParameter:
        {
            const CSTParameterDeclaration* parameter = clause->parameters->parameters[0];
            CheckContext clauseContext = context;
            node->binding = createLocalVariable(
                clauseContext,
                parameter,
                parameter->name,
                typeOfThrownErrors,
                Access::Read);
            node->classifier = typeOfThrownErrors;
            setChild(node, checkStatement(clauseContext, clause->body));
            return node;
        }

    // We declare no variable for the parameters of a clause of a form that we do not
    // support, and that we have reported. The statement of the clause can name those
    // parameters, and each such name would get a report of its own, so we do not
    // check the statement.
    //
    case FormOfCatchClause::NotSupported:
        setChild(node, createErrorStmt(clause->body));
        return node;
    }
    SLANG_UNREACHABLE("a form of `catch` clause that the checker does not know");
}

/// Check the `return` statement `statement`.
///
BodyNode* Checker::checkReturn(const CheckContext& context, const CSTReturnStatement* statement)
{
    // No `return` can stand in a deferred statement, whatever it returns, so we report
    // such a `return` without a look at its value.
    //
    if (context.body->innermostDefer.exists)
    {
        diagnose(
            context,
            Diagnostics::ReturnInsideDefer{
                .stmt = getRangeOfToken(*context.tree, statement->returnKeyword)});
        return createErrorStmt(statement);
    }

    const Value* resultType = context.body->resultType;
    BodyNode* node = createNode(BodyNodeClass::Return, statement);

    // A `return` with a value gives the function its result, which has the result type
    // of the function. A `return` without one fits a function that returns nothing.
    //
    if (statement->value)
    {
        setChild(node, checkTerm(context, statement->value, resultType));
        return node;
    }

    if (resultType == m_values.getUnitType())
        return node;

    // A diagnostic has reported a result type with an error, and we cannot tell whether
    // the function was meant to return a value.
    //
    if (doesValueHaveError(resultType))
        return node;
    diagnose(
        context,
        Diagnostics::ReturnNeedsExpression{
            .stmt = getRangeOfToken(*context.tree, statement->returnKeyword)});
    return node;
}

/// Check `statement`, a `break` or a `continue` statement.
///
BodyNode* Checker::checkJump(const CheckContext& context, const CSTStatement* statement)
{
    const SyntaxTree& tree = *context.tree;
    auto breakStatement = as<CSTBreakStatement>(statement);
    auto continueStatement = as<CSTContinueStatement>(statement);

    // A `break` leaves a loop or a `switch` statement, and a `continue` continues a
    // loop. A jump with a label names the innermost statement around it that has the
    // label, which must be a statement that the jump can leave or continue. Without a
    // label, a jump takes the innermost such statement around it.
    //
    const bool isContinue = continueStatement != nullptr;
    const TokenIndex labelToken = breakStatement ? breakStatement->label : continueStatement->label;
    const UnownedStringSlice label = getSpellingOrEmpty(tree, labelToken);
    const SourceRange rangeOfKeyword = getRangeOfToken(tree, statement->firstToken);
    const List<JumpTarget>& targets = context.body->jumpTargetsAround;
    const Index indexOfTarget = findTargetOfJump(targets, label, isContinue);
    if (indexOfTarget < 0)
    {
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

    // Only a target that a label names can be of a kind that the jump does not
    // allow: a jump without a label takes a target of a kind that it allows.
    //
    const JumpTarget& target = targets[indexOfTarget];
    if (!doesKindOfJumpAllowTarget(target, isContinue))
    {
        diagnose(
            context,
            Diagnostics::JumpLabelOnWrongStatement{
                .label = label,
                .neededStatement = isContinue ? "a loop" : "a loop or a `switch` statement",
                .location = getRangeOfToken(tree, labelToken)});
        return createErrorStmt(statement);
    }

    // A jump in a deferred statement cannot leave that statement, so it cannot take a
    // target around the `defer` statement.
    //
    if (indexOfTarget < context.body->innermostDefer.countOfJumpTargetsAround)
    {
        if (isContinue)
            diagnose(context, Diagnostics::ContinueInsideDefer{.stmt = rangeOfKeyword});
        else
            diagnose(context, Diagnostics::BreakInsideDefer{.stmt = rangeOfKeyword});
        return createErrorStmt(statement);
    }
    BodyNode* node =
        createNode(breakStatement ? BodyNodeClass::Break : BodyNodeClass::Continue, statement);
    node->target = target.loopOrSwitch;
    return node;
}

} // namespace SlangRemastered
