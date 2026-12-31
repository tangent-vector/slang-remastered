// slang-remastered-expressions.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"
#include "slang-remastered/front-end/checker/slang-remastered-lookup.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>

//
// # Checking Expressions
//
// This file implements the part of the checker that turns a term of a function body, or
// of an initial value, into a checked expression of the HIR.
//
// What a term means can depend on where it stands: the literal `1` is an `Int` where
// nothing asks for another type and a `Float` where a `Float` is expected, and a call
// of `+` on two literals has the type that is expected of it. We therefore check a term
// in two steps, as a bidirectional type checker does:
//
// - `prepareTerm` looks at the term alone. The result is a *prepared term*: a checked
//   term already, as most are, or one of the forms that wait for an expected type: an
//   overload set, a literal, or a pending call.
// - `checkTerm` finishes a prepared term of which a value of a given type is expected,
//   and `settleTerm` finishes one of which no type is expected.
//
// A checked term is a value that the front end knows without running the program, an
// expression that computes a value, or an expression that denotes a place with the
// accesses that it allows. A use of a place as a value is a read of it, which
// `checkTerm` and `settleTermAsValue` make explicit as a `Read` node.
//
// A call chooses among the functions that its callee names:
//
// - A candidate is *applicable* when it can take each argument that the call states,
//   and the call can leave out the argument of every other parameter of the candidate,
//   which a parameter with a default value allows. A generic function whose generic
//   arguments the callee does not state can take the call at the generic arguments
//   that `inferGenericArguments` infers from the arguments of the call.
// - One applicable candidate is the callee.
// - Among several applicable candidates, one is *better* than another when it is less
//   general: `f(a: Int)` is better than `f<T>(a: T)`. The call drops each candidate
//   that another is better than, and one candidate that is left is the callee.
// - Several candidates that are left make the call a pending call, and the type that
//   is expected of the call chooses among them. Without such a type, the call takes
//   the one candidate whose parameters have the default types of the arguments.
//
// A function that a type declares without `static` is called on an instance. The
// callee term of a call can give the call such an *instance*: the base of a member
// term, or the instance of the body for a name alone. The instance is not among the
// arguments, and takes no part in the choice of the callee. `buildCall` passes it to
// the callee that the call has chosen, before the arguments, and passes the default
// value of each parameter whose argument the call leaves out, after them.
//
// A call of a function that throws can end with an error in place of a result, and
// a `try` term before the call says that the error goes on from where the call
// stands. The `try` term takes no part in the choice of the callee, so each function
// that works toward the callee carries the term along, and `buildCall` looks at it
// once the callee is known: it requires the term exactly for a callee that throws,
// and `checkDestinationOfError` then requires that the error has somewhere to go,
// which is a `catch` clause around the call, or the caller of a callable that throws
// errors of the same type.
//
// An operator other than `&&` and `||` is a function whose name is the operator, so an
// application of such an operator is a call of the functions that a lookup of the
// operator finds. `&&` and `||` do not always evaluate their second operand, so an
// application of one of them is a conditional, as a term of the form `c ? a : b` is:
// an expression that computes one of two values of one type.
//
// Two types are the same type exactly when they are the same value, because the
// checker handles no conversion between types yet.
//

namespace SlangRemastered
{

namespace
{

/// Get the value of `character` as a digit of a number with the radix `radix`, or
/// `radix` itself, which is the value of no digit, when the character is no such digit.
///
uint64_t getValueOfDigit(char character, uint64_t radix)
{
    uint64_t digit = radix;
    if (character >= '0' && character <= '9')
        digit = uint64_t(character - '0');
    else if (character >= 'a' && character <= 'f')
        digit = uint64_t(character - 'a') + 10;
    else if (character >= 'A' && character <= 'F')
        digit = uint64_t(character - 'A') + 10;
    return digit < radix ? digit : radix;
}

/// Parse the spelling `spelling` of an integer literal that is not malformed.
///
/// Returns `false` when the literal has a suffix, or when its value does not fit an
/// unsigned integer of 64 bits.
///
bool parseIntegerLiteral(UnownedStringSlice spelling, uint64_t& outValue)
{
    // A literal that begins with `0x` or `0b` is hexadecimal or binary, and any other
    // literal is decimal.
    //
    uint64_t radix = 10;
    Index digitOffset = 0;
    if (spelling.getLength() > 2 && spelling[0] == '0')
    {
        const char specifier = spelling[1];
        if (specifier == 'x' || specifier == 'X')
            radix = 16;
        else if (specifier == 'b' || specifier == 'B')
            radix = 2;
        if (radix != 10)
            digitOffset = 2;
    }

    uint64_t value = 0;
    for (Index i = digitOffset; i < spelling.getLength(); i++)
    {
        // An underscore among the digits separates digits, and adds nothing.
        //
        const char character = spelling[i];
        if (character == '_')
            continue;

        // A character that is no digit of the radix begins the suffix of the literal.
        //
        const uint64_t digit = getValueOfDigit(character, radix);
        if (digit == radix)
            return false;

        // The value so far, with one more digit, must still fit 64 bits.
        //
        if (value > (~uint64_t(0) - digit) / radix)
            return false;
        value = value * radix + digit;
    }
    outValue = value;
    return true;
}

/// Parse the spelling `spelling` of a decimal floating-point literal that is not
/// malformed.
///
/// Returns `false` when the literal has a suffix, or is not decimal. A literal that is
/// too large for a `double` gives an infinity.
///
bool parseFloatingPointLiteral(UnownedStringSlice spelling, double& outValue)
{
    // `strtod` reads a number from a string that ends with a null character, and knows
    // no digit separator, so it gets a copy of the spelling without the separators.
    //
    StringBuilder digits;
    for (Index i = 0; i < spelling.getLength(); i++)
    {
        if (spelling[i] != '_')
            digits.appendChar(spelling[i]);
    }
    if (digits.getLength() > 1 && digits[0] == '0' && (digits[1] == 'x' || digits[1] == 'X'))
        return false;

    char* end = nullptr;
    const double value = strtod(digits.getBuffer(), &end);
    if (end != digits.getBuffer() + digits.getLength())
        return false;
    outValue = value;
    return true;
}

/// The largest value of the type `Int` of the core module.
///
const uint64_t kMaxValueOfInt = 0x7fffffff;

/// Does the function of `binding` have the fixity modifier with the keyword `keyword`?
///
bool hasFixityModifier(const DeclBinding* binding, const char* keyword)
{
    auto declaration = as<CSTDeclaration>(binding->syntaxNode);
    SLANG_ASSERT(declaration);
    for (Index i = 0; i < declaration->modifiers.getCount(); i++)
    {
        auto fixityModifier = as<CSTFixityModifier>(declaration->modifiers[i]);
        if (!fixityModifier)
            continue;
        if (getSpellingOrEmpty(*binding->tree, fixityModifier->keyword) ==
            UnownedStringSlice(keyword))
            return true;
    }
    return false;
}

/// Can the function of `binding` implement the operator of a term of the class
/// `termClass`?
///
/// An operator before its operand, an operator after its operand and an operator
/// between two operands are three different operators, and a function says which of
/// them it implements: with the modifier `prefix`, with the modifier `postfix`, or with
/// neither.
///
bool doesFixityOfFunctionFit(const DeclBinding* binding, CSTNodeClass termClass)
{
    const bool isPrefix = hasFixityModifier(binding, "prefix");
    const bool isPostfix = hasFixityModifier(binding, "postfix");
    switch (termClass)
    {
    case CSTNodeClass::PrefixOperatorTerm:
        return isPrefix;
    case CSTNodeClass::PostfixOperatorTerm:
        return isPostfix;
    default:
        return !isPrefix && !isPostfix;
    }
}

/// Is the declaration of `binding` a function or a constructor without generic
/// parameters? A call can take such a function as it stands, where a generic function
/// takes a call only at generic arguments.
///
bool isNonGenericFunction(const DeclBinding* binding)
{
    switch (binding->content->contentClass)
    {
    case DeclContentClass::Func:
    case DeclContentClass::Constructor:
        return true;
    default:
        return false;
    }
}

/// Is the declaration of `binding` a function or a constructor with generic
/// parameters?
///
bool isGenericFunction(const DeclBinding* binding)
{
    if (binding->content->contentClass != DeclContentClass::Generic)
        return false;
    switch (getLeafContent(binding)->contentClass)
    {
    case DeclContentClass::Func:
    case DeclContentClass::Constructor:
        return true;
    default:
        return false;
    }
}

/// Can a call leave out its argument for `parameter`?
///
bool canCallLeaveOutArgumentOf(const DeclBinding* parameter)
{
    // A call that leaves out an argument passes the default value of the parameter.
    // A default value is not a place, so a call cannot leave out the argument of a
    // parameter that takes a place, even when the parameter states a default value.
    //
    if (!getInitialValueOfVariable(parameter->syntaxNode))
        return false;
    return !doesPassingModeTakePlace(getPassingModeOfParameter(parameter));
}

/// Can a call leave out its argument for each parameter of the function of `binding`
/// from the index `firstIndex` on?
///
bool canCallLeaveOutArgumentsFromIndex(const DeclBinding* binding, Index firstIndex)
{
    const auto& parameters = getLeafContent(binding)->parameterScope->bindings;
    for (Index i = firstIndex; i < parameters.getCount(); i++)
    {
        if (!canCallLeaveOutArgumentOf(parameters[i]))
            return false;
    }
    return true;
}

/// Get the noun phrase that names, for a report, the inference that `outcome` says the
/// checker lacks. Returns null when `outcome` is no outcome of an inference that the
/// checker does not carry out yet.
///
const char* getInferenceThatCheckerLacks(OutcomeOfInference outcome)
{
    switch (outcome)
    {
    case OutcomeOfInference::FunctionBeyondInference:
        return "the inference of generic arguments for a function with a generic value "
               "parameter, a pack parameter or a constraint";

    case OutcomeOfInference::NeedsDefaultValue:
        return "a call that leaves a generic parameter to its default value";

    default:
        return nullptr;
    }
}

/// Is `operatorGroup` the group of `&&` or of `||`?
///
/// Such an operator evaluates its second operand only when the first does not decide
/// the result, so it is no call of a function with the operands as its arguments.
///
bool isGroupOfLogicalOperator(InfixOperatorGroup operatorGroup)
{
    switch (operatorGroup)
    {
    case InfixOperatorGroup::LogicalAnd:
    case InfixOperatorGroup::LogicalOr:
        return true;
    default:
        return false;
    }
}

/// Does `prepared` have a *fixed type*: a type that no expected type can change?
///
/// A term of the kind `Value` or `Place` has one. A term of any other kind takes its
/// type from the type that is expected of it, as a literal does, or has no type.
///
bool doesTermHaveFixedType(const PreparedTerm& prepared)
{
    switch (prepared.kind)
    {
    case PreparedTerm::Kind::Value:
    case PreparedTerm::Kind::Place:
        return true;
    default:
        return false;
    }
}

/// Is each declaration of `bindings` overloadable?
///
bool isEveryBindingOverloadable(ConstArrayView<const DeclBinding*> bindings)
{
    for (const DeclBinding* binding : bindings)
    {
        if (!isOverloadable(binding))
            return false;
    }
    return true;
}

/// Is each declaration of `bindings` a function, generic or not?
///
bool isEveryBindingFunction(ConstArrayView<const DeclBinding*> bindings)
{
    for (const DeclBinding* binding : bindings)
    {
        if (!isNonGenericFunction(binding) && !isGenericFunction(binding))
            return false;
    }
    return true;
}

/// Is each function of `functions` called on an instance?
///
bool isEveryFunctionCalledOnInstance(ConstArrayView<const DeclBinding*> functions)
{
    for (const DeclBinding* function : functions)
    {
        if (getInstanceSourceOfCallable(function) != InstanceSource::Receiver)
            return false;
    }
    return true;
}

/// Get the access that a place must allow for an argument that is passed to a
/// parameter with the passing mode `passingMode`, which must be a mode that takes a
/// place.
///
/// An `out` parameter replaces the value that the place holds, and an `inout` or a
/// `ref` parameter changes it where it is.
///
Access::Enum getAccessThatPassingModeNeeds(PassingMode passingMode)
{
    SLANG_ASSERT(doesPassingModeTakePlace(passingMode));
    return passingMode == PassingMode::Out ? Access::Write : Access::Modify;
}

} // namespace

// ## Body Nodes
//

BodyNode* Checker::createNode(BodyNodeClass nodeClass, const CSTNode* syntaxNode)
{
    BodyNode* node = createInArena<BodyNode>();
    node->nodeClass = nodeClass;
    node->syntaxNode = syntaxNode;
    return node;
}

void Checker::setChildren(BodyNode* node, const List<const BodyNode*>& children)
{
    const Index count = children.getCount();
    if (count == 0)
        return;
    node->children = makeConstArrayView(
        m_compileScope.arena.allocateAndCopyArray(children.getBuffer(), size_t(count)),
        count);
}

void Checker::setChild(BodyNode* node, const BodyNode* child)
{
    node->children = makeConstArrayView(m_compileScope.arena.allocateAndCopyArray(&child, 1), 1);
}

/// Create the expression that denotes the instance of the body that the checker is
/// checking with `context`, for the term `term`. The body must have an instance.
///
BodyNode* Checker::createThisExpr(const CheckContext& context, const CSTTerm* term)
{
    SLANG_ASSERT(context.body && context.body->typeOfThis);
    BodyNode* instance = createNode(BodyNodeClass::ThisExpr, term);
    instance->type = context.body->typeOfThis;
    instance->isPlace = true;
    return instance;
}

/// Create the expression that reads the instance of the body that the checker is
/// checking with `context`, for the term `term`. Returns null when `context` has no
/// body context, or the body context of code without an instance.
///
BodyNode* Checker::createReadOfThisOrNull(const CheckContext& context, const CSTTerm* term)
{
    if (!context.body || !context.body->typeOfThis)
        return nullptr;
    BodyNode* instance = createThisExpr(context, term);
    BodyNode* read = createNode(BodyNodeClass::Read, term);
    read->type = instance->type;
    setChild(read, instance);
    return read;
}

BodyNode* Checker::createErrorExpr(const CSTNode* syntaxNode)
{
    BodyNode* node = createNode(BodyNodeClass::ErrorExpr, syntaxNode);
    node->type = m_values.getErrorValue();
    return node;
}

BodyNode* Checker::createBoolConstant(const CSTNode* syntaxNode, bool value)
{
    const Value* typeOfBool = getCoreType("Bool");
    BodyNode* constant = createNode(BodyNodeClass::ValueExpr, syntaxNode);
    constant->value = m_values.getBoolValue(typeOfBool, value);
    constant->type = typeOfBool;
    return constant;
}

const Value* Checker::getCoreType(const char* name)
{
    // The core module is the module that the compile scope holds as such, or the
    // module that the checker checks, while the checker checks the core module itself.
    //
    const DeclBinding* coreModule = m_compileScope.coreModule;
    if (!coreModule)
        coreModule = m_moduleBinding;

    const ConstArrayView<const DeclBinding*> bindings =
        findBindingsWithName(*coreModule->content->memberScope, UnownedStringSlice(name));
    SLANG_ASSERT(bindings.getCount() == 1);
    return m_values.getDirectDeclRef(bindings[0]);
}

PreparedTerm Checker::makeErrorTerm(const CSTTerm* term)
{
    PreparedTerm prepared;
    prepared.kind = PreparedTerm::Kind::Error;
    prepared.syntax = term;
    return prepared;
}

PreparedTerm Checker::makeValueTerm(const CSTTerm* term, BodyNode* expr)
{
    PreparedTerm prepared;
    prepared.kind = PreparedTerm::Kind::Value;
    prepared.syntax = term;
    prepared.expr = expr;
    prepared.type = expr->type;
    return prepared;
}

PreparedTerm Checker::makePlaceTerm(const CSTTerm* term, BodyNode* expr, AccessSet accesses)
{
    SLANG_ASSERT(expr->isPlace);
    PreparedTerm prepared;
    prepared.kind = PreparedTerm::Kind::Place;
    prepared.syntax = term;
    prepared.expr = expr;
    prepared.type = expr->type;
    prepared.accesses = accesses;
    return prepared;
}

PreparedTerm Checker::makeOverloadSetTerm(
    const CheckContext& context,
    const CSTTerm* term,
    UnownedStringSlice name,
    ConstArrayView<const DeclBinding*> functions,
    const Value* container,
    BodyNode* instance)
{
    PreparedTerm prepared;
    prepared.kind = PreparedTerm::Kind::OverloadSet;
    prepared.syntax = term;
    prepared.name = name;
    prepared.instance = instance;

    // A function is no type alias, so the reference to it is a path.
    //
    for (const DeclBinding* function : functions)
    {
        const Value* reference =
            getReferenceThroughContainerOrFromInside(context, function, container);
        SLANG_ASSERT(isValueOfClass(reference, ValueClass::Path));
        prepared.candidates.add(reference);
    }
    return prepared;
}

const Value* Checker::getReferenceThroughContainerOrFromInside(
    const CheckContext& context,
    const DeclBinding* binding,
    const Value* container)
{
    if (container)
        return getReferenceToMember(context, container, binding);
    return getReferenceFromInside(context, binding);
}

// ## Preparing a Term
//

PreparedTerm Checker::prepareTerm(const CheckContext& context, const CSTTerm* term)
{
    // A term that the source text lacks is an `ErrorTerm`: the class `Term` is
    // abstract, so the tree holds no missing node in the place of a term.
    //
    SLANG_ASSERT(!term->hasFlag(CSTNodeFlag::IsMissing));

    switch (term->nodeClass)
    {
    case CSTNodeClass::NameTerm:
        return prepareNameTerm(context, static_cast<const CSTNameTerm*>(term));

    case CSTNodeClass::KeywordTerm:
        return prepareKeywordTerm(context, static_cast<const CSTKeywordTerm*>(term));

    case CSTNodeClass::LiteralTerm:
        return prepareLiteralTerm(context, static_cast<const CSTLiteralTerm*>(term));

    case CSTNodeClass::ParenthesizedTerm:
        return prepareTerm(context, static_cast<const CSTParenthesizedTerm*>(term)->term);

    case CSTNodeClass::TupleTerm:
        return prepareTupleTerm(context, static_cast<const CSTTupleTerm*>(term));

    case CSTNodeClass::MemberTerm:
        return prepareMemberTerm(context, static_cast<const CSTMemberTerm*>(term));

    case CSTNodeClass::CallTerm:
        return prepareCallTerm(context, static_cast<const CSTCallTerm*>(term), nullptr);

    case CSTNodeClass::TryTerm:
        return prepareTryTerm(context, static_cast<const CSTTryTerm*>(term));

    // A `throw` gives no value, so it can stand only where no value is needed. We
    // handle it where it is a statement of its own, which `checkThrow` checks, and
    // nowhere else yet.
    //
    case CSTNodeClass::ThrowTerm:
        diagnoseNotSupportedYet(
            context,
            "a 'throw' that is not a statement of its own",
            getRangeOfNode(*context.tree, term));
        return makeErrorTerm(term);

    case CSTNodeClass::ConditionalTerm:
        return prepareConditionalTerm(context, static_cast<const CSTConditionalTerm*>(term));

    // An application of an operator other than `&&` and `||` is a call of the functions
    // with the name of the operator, with the operands as the arguments.
    // `prepareOperatorTerm` tells those two operators from the others.
    //
    case CSTNodeClass::InfixTerm:
        {
            auto infix = static_cast<const CSTInfixTerm*>(term);
            return prepareOperatorTerm(
                context,
                term,
                infix->operatorToken,
                infix->left,
                infix->right);
        }
    case CSTNodeClass::PrefixOperatorTerm:
        {
            auto prefix = static_cast<const CSTPrefixOperatorTerm*>(term);
            return prepareOperatorTerm(
                context,
                term,
                prefix->operatorToken,
                prefix->operand,
                nullptr);
        }
    case CSTNodeClass::PostfixOperatorTerm:
        {
            auto postfix = static_cast<const CSTPostfixOperatorTerm*>(term);
            return prepareOperatorTerm(
                context,
                term,
                postfix->operatorToken,
                postfix->operand,
                nullptr);
        }

    // The parser has reported an erroneous term.
    //
    case CSTNodeClass::ErrorTerm:
        return makeErrorTerm(term);

    default:
        break;
    }
    diagnoseNotSupportedYet(
        context,
        "an expression of this form",
        getRangeOfNode(*context.tree, term));
    return makeErrorTerm(term);
}

/// Prepare the name `term`.
///
PreparedTerm Checker::prepareNameTerm(const CheckContext& context, const CSTNameTerm* term)
{
    const PreparedTerm prepared = prepareNameWithoutGenericArguments(context, term);
    if (!term->genericArguments)
        return prepared;
    return applyGenericArguments(context, term, prepared, term->genericArguments);
}

/// Prepare the name of `term`, without the generic arguments that the term states
/// after the name.
///
PreparedTerm Checker::prepareNameWithoutGenericArguments(
    const CheckContext& context,
    const CSTNameTerm* term)
{
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const UnownedStringSlice name = getSpellingOrEmpty(*context.tree, term->name);

    // A name alone can find functions that are called on an instance, in the body of a
    // member of their type, which can be one of those functions itself. A call of such
    // a function works on the instance of the body, so the instance of the body, when
    // the body has one, goes along with the functions that the name finds. The
    // instance is only offered here. The body of a member of a nested type has an
    // instance of another type than a function of the outer type takes, and
    // `buildCall` tests the type of the instance once the call has chosen its callee.
    //
    const LookupResult result = lookUpName(context.scope, name);
    switch (result.kind)
    {
    case LookupResultKind::NotFound:
        diagnose(context, Diagnostics::UndefinedIdentifier{.name = name, .location = range});
        return makeErrorTerm(term);

    case LookupResultKind::OneItem:
        {
            PreparedTerm prepared =
                prepareReferenceToBinding(context, term, result.items[0].binding, nullptr);
            if (prepared.kind == PreparedTerm::Kind::OverloadSet)
                prepared.instance = createReadOfThisOrNull(context, term);
            return prepared;
        }

    case LookupResultKind::OverloadSet:
        {
            List<const DeclBinding*> functions;
            for (const LookupItem& item : result.items)
                functions.add(item.binding);
            return makeOverloadSetTerm(
                context,
                term,
                name,
                makeConstArrayView(functions.getBuffer(), functions.getCount()),
                nullptr,
                createReadOfThisOrNull(context, term));
        }

    case LookupResultKind::Ambiguous:
        diagnose(context, Diagnostics::AmbiguousReference{.name = name, .location = range});
        return makeErrorTerm(term);
    }
    SLANG_UNREACHABLE("a lookup result has no kind");
}

/// Prepare `term`, which states the generic arguments of `clause`. `prepared` is the
/// prepared term of `term` without its generic arguments.
///
/// Returns the prepared term of what `prepared` names at the generic arguments, or an
/// error term, after a report, when `prepared` names no generic declaration that takes
/// the arguments.
///
PreparedTerm Checker::applyGenericArguments(
    const CheckContext& context,
    const CSTTerm* term,
    const PreparedTerm& prepared,
    const CSTGenericArgumentsClause* clause)
{
    const SourceRange range = getRangeOfNode(*context.tree, term);
    switch (prepared.kind)
    {
    case PreparedTerm::Kind::Error:
        return prepared;

    case PreparedTerm::Kind::StaticValue:
        {
            const Value* value = specializeStaticValue(context, prepared.value, clause, range);
            if (value == m_values.getErrorValue())
                return makeErrorTerm(term);
            PreparedTerm specialized = prepared;
            specialized.value = value;
            return specialized;
        }

    case PreparedTerm::Kind::OverloadSet:
        return specializeOverloadSet(context, term, prepared, clause);

    // A value or a place of the program is no generic declaration.
    //
    default:
        break;
    }
    diagnose(context, Diagnostics::ExpectedAGeneric{.found = "an expression", .expr = range});
    return makeErrorTerm(term);
}

/// Get the overload set that `term` names: the functions of `overloadSet` that take the
/// generic arguments of `clause`, each at those arguments.
///
/// Returns an error term, after a report, when no function of the set takes the
/// number of the arguments, or when the checker does not take the arguments for a
/// function of the set that takes their number. Returns an error term without a
/// report when an argument has an error, which a diagnostic has reported.
///
PreparedTerm Checker::specializeOverloadSet(
    const CheckContext& context,
    const CSTTerm* term,
    const PreparedTerm& overloadSet,
    const CSTGenericArgumentsClause* clause)
{
    // The generic arguments choose among the functions before a call does: a function
    // stays a candidate when it is generic and takes the number of the arguments.
    //
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const Index argumentCount = clause->arguments.getCount();
    List<const Value*> candidatesThatFit;
    const DeclBinding* firstGenericOfWrongCount = nullptr;
    for (const Value* candidate : overloadSet.candidates)
    {
        if (getContentOfPath(candidate)->contentClass != DeclContentClass::Generic)
            continue;
        const DeclBinding* generic = getBindingOfPath(candidate);
        const FitOfGenericArgumentCount fitOfCount =
            getFitOfGenericArgumentCount(generic, argumentCount);
        if (fitOfCount == FitOfGenericArgumentCount::WrongCount)
        {
            if (!firstGenericOfWrongCount)
                firstGenericOfWrongCount = generic;
            continue;
        }

        // A function that takes the number of the arguments can be the one that the
        // language chooses. When the checker does not take the arguments for it, we
        // therefore refuse the term, even when another function of the set takes them.
        //
        if (!checkFitOfGenericArguments(context, generic, argumentCount, range))
            return makeErrorTerm(term);
        candidatesThatFit.add(candidate);
    }

    // With no candidate left, we report the count that the first generic function
    // takes, or that no function of the name is generic.
    //
    if (candidatesThatFit.getCount() == 0)
    {
        if (firstGenericOfWrongCount)
        {
            reportWrongCountOfGenericArguments(
                context,
                firstGenericOfWrongCount,
                argumentCount,
                range);
        }
        else
        {
            diagnose(
                context,
                Diagnostics::ExpectedAGeneric{.found = String(overloadSet.name), .expr = range});
        }
        return makeErrorTerm(term);
    }

    List<const Value*> arguments;
    if (!checkGenericArgumentsAsTypes(context, clause, arguments))
        return makeErrorTerm(term);

    PreparedTerm specialized = overloadSet;
    specialized.candidates.clear();
    for (const Value* candidate : candidatesThatFit)
    {
        specialized.candidates.add(m_values.getSpecializedValue(
            candidate,
            makeConstArrayView(arguments.getBuffer(), arguments.getCount())));
    }
    return specialized;
}

/// Prepare `term` as a use of the declaration of `binding`, which the term names.
/// `container` is the reference to the module or to the type through which the term
/// reaches the declaration, and is null when the name of the term found the
/// declaration.
///
PreparedTerm Checker::prepareReferenceToBinding(
    const CheckContext& context,
    const CSTTerm* term,
    const DeclBinding* binding,
    const Value* container)
{
    const DeclContentClass leafClass = getLeafContent(binding)->contentClass;
    if (leafClass == DeclContentClass::LocalBinding ||
        isSameOrContainedClass(leafClass, DeclContentClass::Var))
        return prepareVariable(context, term, binding, container);

    // One function is an overload set of one candidate, so that a call treats every
    // function that a name finds in the same way. A generic function is a candidate
    // too: generic arguments after the name make it a function that a call can take,
    // and `resolveCall` reports a call of it without them. The set has no instance
    // here: `prepareNameWithoutGenericArguments` adds the instance of the body to the
    // set of a name alone.
    //
    if (isNonGenericFunction(binding) || isGenericFunction(binding))
    {
        return makeOverloadSetTerm(
            context,
            term,
            binding->name,
            makeConstArrayView(&binding, 1),
            container,
            nullptr);
    }

    // An enum case is a value of its enum, which a reference to the case denotes. A
    // case is no type alias, so the reference to it is a path.
    //
    const SourceRange range = getRangeOfNode(*context.tree, term);
    if (leafClass == DeclContentClass::EnumCase)
    {
        const Value* reference =
            getReferenceThroughContainerOrFromInside(context, binding, container);
        SLANG_ASSERT(isValueOfClass(reference, ValueClass::Path));
        BodyNode* expr = createNode(BodyNodeClass::ValueExpr, term);
        expr->value = reference;
        expr->type = getTypeOfReference(context, reference);
        return makeValueTerm(term, expr);
    }

    // A property and a generic value parameter are values of the program, and we do
    // not build the expressions for them yet. Nor do we build one for an entry point
    // that code names.
    //
    switch (leafClass)
    {
    case DeclContentClass::EntryPoint:
        diagnoseNotSupportedYet(context, "a use of an entry point as a value", range);
        return makeErrorTerm(term);

    case DeclContentClass::Property:
        diagnoseNotSupportedYet(context, "a use of a property as a value", range);
        return makeErrorTerm(term);

    case DeclContentClass::GenericValueParam:
        diagnoseNotSupportedYet(context, "a use of a generic value parameter as a value", range);
        return makeErrorTerm(term);

    default:
        break;
    }

    // Anything else is something that the front end knows without running the program:
    // a type, a module, a generic declaration. The reference to a type alias whose
    // type has an error is the error value, which a diagnostic has reported.
    //
    const Value* reference = getReferenceThroughContainerOrFromInside(context, binding, container);
    if (reference == m_values.getErrorValue())
        return makeErrorTerm(term);
    PreparedTerm prepared;
    prepared.kind = PreparedTerm::Kind::StaticValue;
    prepared.syntax = term;
    prepared.value = reference;
    return prepared;
}

/// Prepare `term` as a use of the variable of `binding`. `container` is the reference
/// to the module or to the type through which the term reaches the variable, and is
/// null when the name of the term found the variable.
///
PreparedTerm Checker::prepareVariable(
    const CheckContext& context,
    const CSTTerm* term,
    const DeclBinding* binding,
    const Value* container)
{
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const DeclContentClass leafClass = getLeafContent(binding)->contentClass;
    switch (leafClass)
    {
    // Validation has reported a variable whose keyword and rate state no category.
    //
    case DeclContentClass::ErrorVar:
        return makeErrorTerm(term);

    // The body that declares a local variable holds what the checker knows about it.
    //
    case DeclContentClass::LocalBinding:
        {
            SLANG_ASSERT(context.body);
            const LocalInfo* local = context.body->locals.tryGetValue(binding);
            SLANG_ASSERT(local);
            BodyNode* expr = createNode(BodyNodeClass::ValueExpr, term);
            expr->value = m_values.getDirectDeclRef(binding);
            expr->type = local->type;
            expr->isPlace = true;
            return makePlaceTerm(term, expr, local->accesses);
        }

    // A field is a part of an instance, and a name alone reaches the field of the
    // instance that `this` denotes. The body has such an instance when it is the body
    // of a member of the type that declares the field.
    //
    case DeclContentClass::Field:
        {
            const DeclBinding* typeThatDeclaresField = binding->scope->owner->binding;
            const Value* typeOfThis = context.body ? context.body->typeOfThis : nullptr;
            if (!typeOfThis || getBindingOfPath(typeOfThis) != typeThatDeclaresField)
            {
                diagnose(
                    context,
                    Diagnostics::NoInstanceInScope{.name = binding->name, .location = range});
                return makeErrorTerm(term);
            }

            return prepareFieldOfInstance(
                context,
                term,
                binding,
                createThisExpr(context, term),
                context.body->accessesOfThis);
        }

    default:
        break;
    }

    // Any other variable is a place by itself, which a reference to its declaration
    // denotes. A variable is no type alias, so the reference to it is a path.
    //
    const Value* reference = getReferenceThroughContainerOrFromInside(context, binding, container);
    SLANG_ASSERT(isValueOfClass(reference, ValueClass::Path));
    BodyNode* expr = createNode(BodyNodeClass::ValueExpr, term);
    expr->value = reference;
    expr->type = getTypeOfReference(context, reference);
    expr->isPlace = true;

    // The value of a compile-time constant is its initial value, so code that uses the
    // constant depends on that value as well as on the type of the constant. Asking
    // for it here makes constants that are defined through each other a cycle of
    // facts, which the checker reports. A constant whose type has an error has been
    // reported already, and gets no second report.
    //
    const bool isConstantWithType =
        leafClass == DeclContentClass::CompileTimeConstant && !doesTypeHaveError(expr->type);
    if (isConstantWithType)
        requireFact(context.run, Analysis::Initializer, binding);

    return makePlaceTerm(term, expr, getAccessesOfVariable(binding));
}

/// Prepare `term` as the field of `field` of the instance that `instance` denotes or
/// computes. `accessesOfInstance` are the accesses that the instance allows when it is
/// a place.
///
PreparedTerm Checker::prepareFieldOfInstance(
    const CheckContext& context,
    const CSTTerm* term,
    const DeclBinding* field,
    BodyNode* instance,
    AccessSet accessesOfInstance)
{
    // A field of an instance is a part of the instance: a place when the instance is a
    // place, and a value otherwise.
    //
    BodyNode* expr = createNode(BodyNodeClass::Member, term);
    expr->value = getReferenceToMember(context, instance->type, field);
    expr->type = getTypeOfReference(context, expr->value);
    expr->isPlace = instance->isPlace;
    setChild(expr, instance);
    if (!instance->isPlace)
        return makeValueTerm(term, expr);

    // The field allows what its instance allows. A field that the keyword `let`
    // declares allows reading alone, except in the instance that a constructor fills
    // in, where a write is what gives the field its value.
    //
    const bool isInstanceOfConstructor =
        instance->nodeClass == BodyNodeClass::ThisExpr &&
        context.body->callable->contentClass == DeclContentClass::Constructor;
    AccessSet accesses = accessesOfInstance;
    if (!isInstanceOfConstructor)
        accesses &= getAccessesOfVariable(field);
    return makePlaceTerm(term, expr, accesses);
}

/// Prepare the keyword term `term`.
///
PreparedTerm Checker::prepareKeywordTerm(const CheckContext& context, const CSTKeywordTerm* term)
{
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const UnownedStringSlice keyword = getSpellingOrEmpty(*context.tree, term->keyword);

    const bool isTrue = keyword == UnownedStringSlice("true");
    if (isTrue || keyword == UnownedStringSlice("false"))
        return makeValueTerm(term, createBoolConstant(term, isTrue));

    if (keyword == UnownedStringSlice("this"))
    {
        // `this` denotes the instance that a member of a type works on, and only the
        // body of such a member has one.
        //
        if (!context.body || !context.body->typeOfThis)
        {
            diagnose(context, Diagnostics::NoInstanceInScope{.name = keyword, .location = range});
            return makeErrorTerm(term);
        }
        return makePlaceTerm(term, createThisExpr(context, term), context.body->accessesOfThis);
    }

    // `none` and `nullptr` are values of types that need a generic of the core module.
    //
    StringBuilder construct;
    construct << "the keyword '" << keyword << "' as an expression";
    diagnoseNotSupportedYet(context, construct.produceString(), range);
    return makeErrorTerm(term);
}

/// Prepare the literal `term`.
///
PreparedTerm Checker::prepareLiteralTerm(const CheckContext& context, const CSTLiteralTerm* term)
{
    // The lexer has reported a malformed literal, whose spelling need not have the form
    // of a literal.
    //
    const Token& token = context.tree->tokenList->tokens[term->literal];
    if (token.isMalformed())
        return makeErrorTerm(term);

    const SourceRange range = getRangeOfNode(*context.tree, term);
    PreparedTerm prepared;
    prepared.kind = PreparedTerm::Kind::Literal;
    prepared.syntax = term;

    // A numeric literal is held as the constant of its default type: an integer
    // literal is an `Int` when no other type is expected of it, and a floating-point
    // literal is a `Float`.
    //
    switch (token.getKind())
    {
    // We test an integer literal against the range of `Int` here, before the expected
    // type is known and without regard to a `-` before the literal, which is an
    // operator that applies to it. A literal that does not fit `Int` is therefore
    // reported even where a `Float` is expected, and the smallest `Int` cannot be
    // written as a literal.
    //
    case LexemeKind::IntegerLiteral:
        {
            uint64_t value = 0;
            if (!parseIntegerLiteral(token.getSpelling(), value) || value > kMaxValueOfInt)
            {
                diagnoseNotSupportedYet(
                    context,
                    "an integer literal with a suffix, or one that does not fit the type 'Int'",
                    range);
                return makeErrorTerm(term);
            }
            prepared.type = getCoreType("Int");
            prepared.value = m_values.getIntValue(prepared.type, int64_t(value));
            return prepared;
        }

    case LexemeKind::FloatingPointLiteral:
        {
            double value = 0;
            if (!parseFloatingPointLiteral(token.getSpelling(), value))
            {
                diagnoseNotSupportedYet(
                    context,
                    "a floating-point literal with a suffix, or one that is not decimal",
                    range);
                return makeErrorTerm(term);
            }
            // The type `Float` has 32 bits. A literal that is larger than every value
            // of the type becomes an infinity, and a literal that is closer to zero
            // than every other value of the type becomes zero. Both are warnings, as
            // they are in the legacy front end.
            //
            if (value > double(FLT_MAX))
            {
                value = double(INFINITY);
                diagnose(
                    context,
                    Diagnostics::FloatLiteralUnrepresentable{
                        .type = "Float",
                        .literal = token.getSpelling(),
                        .convertedValue = "infinity",
                        .location = range});
            }
            else if (value != 0 && value < double(FLT_TRUE_MIN))
            {
                value = 0;
                diagnose(
                    context,
                    Diagnostics::FloatLiteralTooSmall{
                        .literal = token.getSpelling(),
                        .type = "Float",
                        .convertedValue = "0",
                        .location = range});
            }
            prepared.type = getCoreType("Float");
            prepared.value = m_values.getFloatValue(prepared.type, value);
            return prepared;
        }

    default:
        break;
    }
    diagnoseNotSupportedYet(context, "a literal of this kind", range);
    return makeErrorTerm(term);
}

/// Prepare the tuple `term`.
///
PreparedTerm Checker::prepareTupleTerm(const CheckContext& context, const CSTTupleTerm* term)
{
    // A tuple settles each of its elements: the checker does not pass the element types
    // of a tuple type that is expected of the tuple down to the elements yet.
    //
    List<const BodyNode*> elements;
    List<const Value*> elementTypes;
    for (Index i = 0; i < term->elements.getCount(); i++)
    {
        BodyNode* element = settleTermAsValue(context, prepareTerm(context, term->elements[i]));
        elements.add(element);
        elementTypes.add(element->type);
    }
    BodyNode* expr = createNode(BodyNodeClass::MakeTuple, term);
    expr->type = m_values.getTupleType(
        makeConstArrayView(elementTypes.getBuffer(), elementTypes.getCount()));
    setChildren(expr, elements);
    return makeValueTerm(term, expr);
}

/// Prepare the member access `term`.
///
PreparedTerm Checker::prepareMemberTerm(const CheckContext& context, const CSTMemberTerm* term)
{
    const PreparedTerm prepared = prepareMemberWithoutGenericArguments(context, term);
    if (!term->genericArguments)
        return prepared;
    return applyGenericArguments(context, term, prepared, term->genericArguments);
}

/// Prepare the member access `term`, without the generic arguments that the term
/// states after the name of the member.
///
PreparedTerm Checker::prepareMemberWithoutGenericArguments(
    const CheckContext& context,
    const CSTMemberTerm* term)
{
    const PreparedTerm base = settleTerm(context, prepareTerm(context, term->base));
    if (base.kind == PreparedTerm::Kind::Error)
        return makeErrorTerm(term);

    const SourceRange range = getRangeOfNode(*context.tree, term);
    const UnownedStringSlice name = getSpellingOrEmpty(*context.tree, term->name);

    // The members of a module or of a type are the declarations of its member scope.
    // The base is such a container itself, which makes the access a static one, or a
    // value or a place whose type is one. A type with an error has been reported, and
    // we report nothing about its members.
    //
    const bool isBaseStatic = base.kind == PreparedTerm::Kind::StaticValue;
    const Value* container = isBaseStatic ? base.value : base.type;
    if (doesTypeHaveError(container))
        return makeErrorTerm(term);

    ConstArrayView<const DeclBinding*> members;
    if (const Scope* memberScope = getMemberScopeOfContainer(container))
        members = findBindingsWithName(*memberScope, name);
    if (members.getCount() == 0)
    {
        StringBuilder containerText;
        appendValue(containerText, container);
        diagnose(
            context,
            Diagnostics::NoMemberOfNameInType{
                .name = name,
                .type = containerText.produceString(),
                .expr = range});
        return makeErrorTerm(term);
    }

    // Several members with one name are the candidates of a call when each of them is
    // overloadable, and leave the name ambiguous otherwise, as they do for a name that
    // a lookup finds.
    //
    if (members.getCount() > 1 && !isEveryBindingOverloadable(members))
    {
        diagnose(context, Diagnostics::AmbiguousReference{.name = name, .location = range});
        return makeErrorTerm(term);
    }

    // A member of a module or of a type is used as a name that finds the member is: a
    // variable is a place, a function is a candidate of a call, and anything else is a
    // value that the front end knows without running the program.
    //
    const DeclBinding* member = members[0];
    const DeclContentClass memberClass = getLeafContent(member)->contentClass;
    if (isBaseStatic)
    {
        if (memberClass == DeclContentClass::Field)
        {
            diagnose(context, Diagnostics::NoInstanceInScope{.name = name, .location = range});
            return makeErrorTerm(term);
        }
        if (members.getCount() == 1)
            return prepareReferenceToBinding(context, term, member, container);

        // A name that is reached through a module or a type gives a call no instance.
        //
        return makeOverloadSetTerm(context, term, name, members, container, nullptr);
    }

    // Of the members of an instance, we handle its fields, and its functions that are
    // called on an instance. Such functions are the candidates of a call that works on
    // the value of the base.
    //
    if (memberClass == DeclContentClass::Field)
        return prepareFieldOfInstance(context, term, member, base.expr, base.accesses);
    if (!isEveryBindingFunction(members))
    {
        diagnoseNotSupportedYet(
            context,
            "a member of an instance that is neither a field nor a function",
            range);
        return makeErrorTerm(term);
    }

    // The language lets a call name a `static` function through an instance, which we
    // do not handle yet. One such function among the members makes us refuse them all,
    // because a call chooses among all the functions with the name, and the callee
    // that the language chooses could be the one that we leave out.
    //
    if (!isEveryFunctionCalledOnInstance(members))
    {
        diagnoseNotSupportedYet(
            context,
            "a `static` function that is named through an instance",
            range);
        return makeErrorTerm(term);
    }
    return makeOverloadSetTerm(
        context,
        term,
        name,
        members,
        container,
        settleTermAsValue(context, base));
}

// ## Conditionals
//

/// Create the expression of the type `type` that computes `condition`, and then
/// `valueWhenTrue` when the condition holds and `valueWhenFalse` when it does not.
///
BodyNode* Checker::createConditional(
    const CSTTerm* term,
    const Value* type,
    const BodyNode* condition,
    const BodyNode* valueWhenTrue,
    const BodyNode* valueWhenFalse)
{
    BodyNode* conditional = createNode(BodyNodeClass::Conditional, term);
    conditional->type = type;
    List<const BodyNode*> children;
    children.add(condition);
    children.add(valueWhenTrue);
    children.add(valueWhenFalse);
    setChildren(conditional, children);
    return conditional;
}

/// Prepare the conditional term `term`, which has the form `c ? a : b`.
///
PreparedTerm Checker::prepareConditionalTerm(
    const CheckContext& context,
    const CSTConditionalTerm* term)
{
    const BodyNode* condition = checkTermAsBool(context, prepareTerm(context, term->condition));
    const PreparedTerm whenTrue = prepareTerm(context, term->thenTerm);
    const PreparedTerm whenFalse = prepareTerm(context, term->elseTerm);

    // The two values of a conditional have one type, which is the type of the
    // conditional. The first value decides that type, and the second value is checked
    // against it, unless only the second value has a fixed type: the second value then
    // decides, so that a literal takes the type of the value that it stands beside. A
    // value without a fixed type that decides, as the first of two literals does,
    // decides with its default type. The type that is expected of the conditional does
    // not help to decide yet.
    //
    const BodyNode* valueWhenTrue = nullptr;
    const BodyNode* valueWhenFalse = nullptr;
    const Value* type = nullptr;
    const bool doesOnlySecondValueHaveFixedType =
        !doesTermHaveFixedType(whenTrue) && doesTermHaveFixedType(whenFalse);
    if (doesOnlySecondValueHaveFixedType)
    {
        valueWhenFalse = settleTermAsValue(context, whenFalse);
        type = valueWhenFalse->type;
        valueWhenTrue = checkTerm(context, whenTrue, type);
    }
    else
    {
        valueWhenTrue = settleTermAsValue(context, whenTrue);
        type = valueWhenTrue->type;
        valueWhenFalse = checkTerm(context, whenFalse, type);
    }

    // A value with an error has been reported, and it leaves the conditional without
    // a type that both values have. The conditional is then a term with an error too,
    // so that the code around it does not report the same mistake again as a
    // conditional of the wrong type.
    //
    if (doesTypeHaveError(valueWhenTrue->type) || doesTypeHaveError(valueWhenFalse->type))
        return makeErrorTerm(term);
    return makeValueTerm(
        term,
        createConditional(term, type, condition, valueWhenTrue, valueWhenFalse));
}

/// Prepare `term` as the application of `&&` or of `||`, whichever has the group
/// `operatorGroup`, to `firstOperand` and `secondOperand`.
///
PreparedTerm Checker::prepareLogicalOperatorTerm(
    const CheckContext& context,
    const CSTTerm* term,
    InfixOperatorGroup operatorGroup,
    const PreparedTerm& firstOperand,
    const PreparedTerm& secondOperand)
{
    SLANG_ASSERT(isGroupOfLogicalOperator(operatorGroup));
    const Value* typeOfBool = getCoreType("Bool");
    const BodyNode* first = checkTermAsBool(context, firstOperand);
    const BodyNode* second = checkTermAsBool(context, secondOperand);

    // Each of the two operators is a conditional on its first operand, in which the
    // second operand is one value and a constant is the other: `a || b` is `true` when
    // `a` holds and `b` otherwise, and `a && b` is `b` when `a` holds and `false`
    // otherwise.
    //
    if (operatorGroup == InfixOperatorGroup::LogicalOr)
    {
        return makeValueTerm(
            term,
            createConditional(term, typeOfBool, first, createBoolConstant(term, true), second));
    }
    return makeValueTerm(
        term,
        createConditional(term, typeOfBool, first, second, createBoolConstant(term, false)));
}

// ## Calls
//

/// Prepare the `try` term `term`.
///
PreparedTerm Checker::prepareTryTerm(const CheckContext& context, const CSTTryTerm* term)
{
    // A `try` says that the errors of a call go on from where the call stands, so its
    // operand is a call, with or without parentheses around it.
    //
    const CSTTerm* operand = term->operand;
    while (auto parenthesized = as<CSTParenthesizedTerm>(operand))
        operand = parenthesized->term;
    if (auto call = as<CSTCallTerm>(operand))
        return prepareCallTerm(context, call, term);

    // The parser has reported an operand that is an erroneous term. We report any
    // other operand, and go on with it as if the `try` did not stand before it.
    //
    if (is<CSTErrorTerm>(operand))
        return makeErrorTerm(term);
    diagnose(
        context,
        Diagnostics::TryClauseMustApplyToInvokeExpr{.expr = getRangeOfNode(*context.tree, term)});
    return prepareTerm(context, operand);
}

/// Prepare the call `term`. `tryTerm` is the `try` term whose operand the call is, or
/// null when the call is the operand of no `try` term.
///
PreparedTerm Checker::prepareCallTerm(
    const CheckContext& context,
    const CSTCallTerm* term,
    const CSTTryTerm* tryTerm)
{
    // The arguments are prepared whatever the callee turns out to be, so that a mistake
    // that preparing an argument finds is reported even when the callee has an error.
    //
    const PreparedTerm callee = prepareTerm(context, term->callee);
    List<PreparedTerm> arguments;
    const auto& argumentNodes = term->arguments->arguments;
    for (Index i = 0; i < argumentNodes.getCount(); i++)
    {
        auto positional = as<CSTPositionalArgument>(argumentNodes[i]);
        SLANG_ASSERT(positional);
        arguments.add(prepareTerm(context, positional->value));
    }

    const SourceRange range = getRangeOfNode(*context.tree, term);
    switch (callee.kind)
    {
    case PreparedTerm::Kind::Error:
        return makeErrorTerm(term);

    case PreparedTerm::Kind::OverloadSet:
        return resolveCall(
            context,
            term,
            callee.name,
            callee.candidates,
            arguments,
            callee.instance,
            tryTerm);

    // A call of a struct creates a value of the struct, with one of its constructors.
    //
    case PreparedTerm::Kind::StaticValue:
        {
            if (!isValueOfClass(callee.value, ValueClass::Path))
                break;
            const DeclContent* typeContent = getContentOfPath(callee.value);
            if (typeContent->contentClass != DeclContentClass::Struct)
                break;

            // The call reaches each constructor through the struct, so a constructor
            // of a generic struct is reached at the generic arguments of the struct.
            //
            List<const Value*> constructors;
            for (const DeclBinding* member : typeContent->memberScope->bindings)
            {
                if (getLeafContent(member)->contentClass == DeclContentClass::Constructor)
                    constructors.add(getReferenceToMember(context, callee.value, member));
            }
            // A constructor creates the instance that it works on, so the call gives
            // it none.
            //
            return resolveCall(
                context,
                term,
                typeContent->binding->name,
                constructors,
                arguments,
                nullptr,
                tryTerm);
        }

    default:
        break;
    }

    // The language has other things that a call can name, such as a value of a
    // function type, a generic struct without its generic arguments and an enum, and
    // we handle none of them yet.
    //
    diagnoseNotSupportedYet(
        context,
        "a call whose callee is neither a function nor a struct type",
        range);
    return makeErrorTerm(term);
}

/// Prepare `term` as an application of the operator at `operatorToken` to
/// `firstOperand`, and to `secondOperand` when the operator stands between two operands.
///
PreparedTerm Checker::prepareOperatorTerm(
    const CheckContext& context,
    const CSTTerm* term,
    TokenIndex operatorToken,
    const CSTTerm* firstOperand,
    const CSTTerm* secondOperand)
{
    List<PreparedTerm> arguments;
    arguments.add(prepareTerm(context, firstOperand));
    if (secondOperand)
        arguments.add(prepareTerm(context, secondOperand));

    const SourceRange operatorRange = getRangeOfToken(*context.tree, operatorToken);
    const UnownedStringSlice name = getSpellingOrEmpty(*context.tree, operatorToken);

    // `&&` and `||` are no calls, because they do not always evaluate their second
    // operand.
    //
    const LexemeKind operatorKind = context.tree->tokenList->tokens[operatorToken].getKind();
    const InfixOperatorGroup operatorGroup = getOperatorInfo(operatorKind).infixGroup;
    if (secondOperand && isGroupOfLogicalOperator(operatorGroup))
    {
        return prepareLogicalOperatorTerm(context, term, operatorGroup, arguments[0], arguments[1]);
    }

    // Any other operator is the name of the functions that implement it, and a lookup
    // finds them as it finds the functions of any name. A compound assignment is such
    // an operator: its functions take the first operand as a place that they change.
    //
    const LookupResult result = lookUpName(context.scope, name);
    List<const Value*> candidates;
    for (const LookupItem& item : result.items)
    {
        const bool isFunction =
            isNonGenericFunction(item.binding) || isGenericFunction(item.binding);
        if (!isFunction)
            continue;
        if (!doesFixityOfFunctionFit(item.binding, term->nodeClass))
            continue;
        candidates.add(getReferenceFromInside(context, item.binding));
    }
    if (candidates.getCount() == 0)
    {
        diagnose(
            context,
            Diagnostics::UndefinedIdentifier{.name = name, .location = operatorRange});
        return makeErrorTerm(term);
    }
    // An operator works on its operands alone, so the call gives its function no
    // instance. An application of an operator is the operand of no `try` term: the
    // operand of such a term is a call term.
    //
    return resolveCall(context, term, name, candidates, arguments, nullptr, nullptr);
}

/// Append to `builder` the default types of `arguments`, between parentheses, for a
/// message. An argument without a default type is described by what it is.
///
void Checker::appendTypesOfArguments(
    const CheckContext& context,
    StringBuilder& builder,
    const List<PreparedTerm>& arguments)
{
    builder << "(";
    for (Index i = 0; i < arguments.getCount(); i++)
    {
        if (i != 0)
            builder << ", ";
        const PreparedTerm& argument = arguments[i];
        if (const Value* type = getDefaultType(context, argument))
        {
            appendValue(builder, type);
            continue;
        }

        switch (argument.kind)
        {
        case PreparedTerm::Kind::StaticValue:
            builder << "<";
            appendDescriptionOfValue(builder, argument.value);
            builder << ">";
            break;

        case PreparedTerm::Kind::OverloadSet:
            builder << "<function '" << argument.name << "'>";
            break;

        case PreparedTerm::Kind::PendingCall:
            builder << "<ambiguous call of '" << argument.name << "'>";
            break;

        default:
            SLANG_UNREACHABLE("a prepared term of this kind has a default type");
        }
    }
    builder << ")";
}

/// Find, among `candidates`, the one function whose declared parameters have the
/// default types of `arguments`. Returns null when no candidate has them, or more than
/// one.
///
/// Each candidate must declare a parameter for each argument. A parameter that a
/// candidate declares after those, for which the call passes a default value, does not
/// help to choose.
///
const Value* Checker::findCandidateOfDefaultTypes(
    const CheckContext& context,
    const List<const Value*>& candidates,
    const List<PreparedTerm>& arguments)
{
    // The default type of an argument is the same for every candidate.
    //
    List<const Value*> defaultTypes;
    for (const PreparedTerm& argument : arguments)
        defaultTypes.add(getDefaultType(context, argument));

    const Value* candidateOfDefaultTypes = nullptr;
    for (const Value* candidate : candidates)
    {
        const Value* funcType = getTypeOfReference(context, candidate);
        const ConstArrayView<const Value*> params =
            getDeclaredParamsOfFuncType(funcType, getBindingOfPath(candidate));
        SLANG_ASSERT(params.getCount() >= arguments.getCount());
        bool doParamsHaveDefaultTypes = true;
        for (Index i = 0; i < arguments.getCount() && doParamsHaveDefaultTypes; i++)
            doParamsHaveDefaultTypes = getTypeOfFuncTypeParam(params[i]) == defaultTypes[i];
        if (!doParamsHaveDefaultTypes)
            continue;

        // A second such candidate leaves the choice open.
        //
        if (candidateOfDefaultTypes)
            return nullptr;
        candidateOfDefaultTypes = candidate;
    }
    return candidateOfDefaultTypes;
}

/// Get the default type of `prepared`: the type that the term has when no type is
/// expected of it. Returns null for a term that has no default type: an overload set,
/// a static value, or a pending call that its defaults do not decide.
///
const Value* Checker::getDefaultType(const CheckContext& context, const PreparedTerm& prepared)
{
    switch (prepared.kind)
    {
    case PreparedTerm::Kind::Error:
        return m_values.getErrorValue();

    case PreparedTerm::Kind::Value:
    case PreparedTerm::Kind::Place:
    case PreparedTerm::Kind::Literal:
        return prepared.type;

    // A pending call has the result type of the candidate that it takes when no type
    // is expected of it.
    //
    case PreparedTerm::Kind::PendingCall:
        {
            const Value* candidate = prepared.candidateOfDefaultTypes;
            if (!candidate)
                return nullptr;
            return getResultTypeOfFuncType(getTypeOfReference(context, candidate));
        }

    case PreparedTerm::Kind::StaticValue:
    case PreparedTerm::Kind::OverloadSet:
        return nullptr;
    }
    SLANG_UNREACHABLE("a prepared term has no kind");
}

/// Does `prepared` have an error that a diagnostic has reported: is it of the kind
/// `Error`, or a value or a place whose type has an error?
///
bool Checker::doesTermHaveError(const PreparedTerm& prepared) const
{
    switch (prepared.kind)
    {
    case PreparedTerm::Kind::Error:
        return true;

    case PreparedTerm::Kind::Value:
    case PreparedTerm::Kind::Place:
        return doesTypeHaveError(prepared.type);

    default:
        return false;
    }
}

/// Can the literal `literal` have the type `type`?
///
/// A literal can have its default type, and an integer literal can be a `Float` as
/// well.
///
bool Checker::canLiteralHaveType(const PreparedTerm& literal, const Value* type)
{
    SLANG_ASSERT(literal.kind == PreparedTerm::Kind::Literal);
    if (literal.type == type)
        return true;
    if (!isValueOfClass(literal.value, ValueClass::IntValue))
        return false;
    return type == getCoreType("Float");
}

/// Can `argument` be passed to a parameter of the type `paramType` with the passing
/// mode `passingMode`?
///
/// The function reports nothing. `passArgument` does the passing.
///
bool Checker::canPass(
    const CheckContext& context,
    const PreparedTerm& argument,
    const Value* paramType,
    PassingMode passingMode)
{
    // An argument with an error rules no candidate out: its mistake has been reported,
    // and the candidate can be the one that the code means.
    //
    if (doesTermHaveError(argument))
        return true;

    // A parameter that takes a place takes one that holds a value of its type and
    // allows what the callee does to it. A type with an error has been reported, and
    // rules no place out, but the mode of the parameter is known all the same: an
    // argument that is no place, or that does not allow what the mode needs, cannot
    // be passed whatever the type is.
    //
    if (doesPassingModeTakePlace(passingMode))
    {
        if (argument.kind != PreparedTerm::Kind::Place)
            return false;
        if ((argument.accesses & getAccessThatPassingModeNeeds(passingMode)) == 0)
            return false;
        if (doesTypeHaveError(paramType))
            return true;
        return argument.type == paramType;
    }

    // A parameter that takes a value, and whose type has an error, rules no candidate
    // out either.
    //
    if (doesTypeHaveError(paramType))
        return true;

    switch (argument.kind)
    {
    case PreparedTerm::Kind::Value:
    case PreparedTerm::Kind::Place:
        return argument.type == paramType;

    case PreparedTerm::Kind::Literal:
        return canLiteralHaveType(argument, paramType);

    // A pending call can be passed when one of its candidates returns the type of the
    // parameter. A candidate whose result type has an error rules nothing out, as an
    // argument with an error does not.
    //
    case PreparedTerm::Kind::PendingCall:
        for (const Value* candidate : argument.candidates)
        {
            const Value* funcType = getTypeOfReference(context, candidate);
            const Value* resultType = getResultTypeOfFuncType(funcType);
            if (resultType == paramType)
                return true;
            if (doesTypeHaveError(resultType))
                return true;
        }
        return false;

    // An overload set and a static value are no values of the program.
    //
    default:
        return false;
    }
}

/// Resolve the call `term`: choose its callee among `candidates`, the functions with
/// the name `name`, for the arguments `arguments`. `instance` computes the instance on
/// which a candidate is called when it takes one, and is null when the call gives no
/// instance. `tryTerm` is the `try` term whose operand the call is, or null.
///
/// Returns the built call when one candidate is applicable, and a pending call when
/// several are. Returns an error term, after a report, when no candidate is
/// applicable, or when a candidate is one that the checker cannot judge yet. Returns
/// an error term without a report when an argument with an error, which a diagnostic
/// has reported, keeps the checker from judging a candidate.
///
PreparedTerm Checker::resolveCall(
    const CheckContext& context,
    const CSTTerm* term,
    UnownedStringSlice name,
    const List<const Value*>& candidates,
    const List<PreparedTerm>& arguments,
    BodyNode* instance,
    const CSTTryTerm* tryTerm)
{
    // We collect the applicable candidates, and note the candidates that we cannot
    // judge: those whose generic arguments an error keeps us from inferring, and those
    // whose generic arguments the checker cannot infer yet. The instance of the call
    // is not among its arguments, and does not help to choose: `buildCall` passes it
    // to the candidate that the call chooses.
    //
    List<ApplicableCandidate> applicableCandidates;
    bool isAnyCandidateBlockedByError = false;
    const char* inferenceThatCheckerLacks = nullptr;
    for (const Value* candidate : candidates)
    {
        OutcomeOfInference outcomeOfInference = OutcomeOfInference::Inferred;
        const Value* callee =
            findCalleeForArguments(context, candidate, arguments, outcomeOfInference);
        if (outcomeOfInference == OutcomeOfInference::BlockedByError)
            isAnyCandidateBlockedByError = true;
        if (!inferenceThatCheckerLacks)
            inferenceThatCheckerLacks = getInferenceThatCheckerLacks(outcomeOfInference);
        if (callee)
            applicableCandidates.add(ApplicableCandidate{candidate, callee});
    }

    // A candidate that we cannot judge can be the one that the language chooses, even
    // over an applicable candidate, so a call with such a candidate has no callee that
    // we can name. When an error keeps us from judging the candidate, a diagnostic
    // has reported the error, and the call gets no report of its own.
    //
    const SourceRange range = getRangeOfNode(*context.tree, term);
    if (isAnyCandidateBlockedByError)
        return makeErrorTerm(term);
    if (inferenceThatCheckerLacks)
    {
        diagnoseNotSupportedYet(context, inferenceThatCheckerLacks, range);
        return makeErrorTerm(term);
    }

    if (applicableCandidates.getCount() == 0)
    {
        StringBuilder argumentTypes;
        appendTypesOfArguments(context, argumentTypes, arguments);
        diagnose(
            context,
            Diagnostics::NoApplicableOverloadForNameWithArgs{
                .name = name,
                .args = argumentTypes.produceString(),
                .expr = range});
        return makeErrorTerm(term);
    }
    if (applicableCandidates.getCount() == 1)
    {
        const Value* callee = applicableCandidates[0].callee;
        return buildCall(context, term, callee, arguments, instance, tryTerm);
    }

    // Several candidates are applicable. An argument with an error can be passed to
    // every parameter, so it cannot help to choose among them, and its mistake has been
    // reported: the call gets no report of its own.
    //
    for (const PreparedTerm& argument : arguments)
    {
        if (doesTermHaveError(argument))
            return makeErrorTerm(term);
    }

    // The call drops each candidate that another applicable candidate is better than.
    // One candidate that is left is the callee, and several wait for the type that is
    // expected of the call.
    //
    List<const Value*> callees;
    appendCalleesOfBestCandidates(context, applicableCandidates, arguments.getCount(), callees);
    if (callees.getCount() == 1)
        return buildCall(context, term, callees[0], arguments, instance, tryTerm);

    PreparedTerm pending;
    pending.kind = PreparedTerm::Kind::PendingCall;
    pending.syntax = term;
    pending.name = name;
    pending.candidates = callees;
    pending.arguments = arguments;
    pending.instance = instance;
    pending.tryTerm = tryTerm;
    pending.candidateOfDefaultTypes = findCandidateOfDefaultTypes(context, callees, arguments);
    return pending;
}

/// Get the reference at which `candidate`, a function that the callee term of a call
/// names, takes `arguments`, the arguments of the call. Returns null when the
/// candidate is not applicable.
///
/// The reference is `candidate` itself, or, for a generic function that the callee
/// term gives no generic arguments, the function at the generic arguments that
/// `inferGenericArguments` infers. For such a function, the function sets
/// `outOutcomeOfInference` to what the inference found, and it leaves
/// `outOutcomeOfInference` as it is for any other candidate.
///
/// The function reports nothing.
///
const Value* Checker::findCalleeForArguments(
    const CheckContext& context,
    const Value* candidate,
    const List<PreparedTerm>& arguments,
    OutcomeOfInference& outOutcomeOfInference)
{
    // A subscript is overloadable as well, and has no name by which a call could find
    // it.
    //
    const DeclBinding* function = getBindingOfPath(candidate);
    const DeclContent* callable = getLeafContent(function);
    const bool isFunction = callable->contentClass == DeclContentClass::Func ||
                            callable->contentClass == DeclContentClass::Constructor;
    SLANG_ASSERT(isFunction);

    // A candidate is applicable when it declares a parameter for each argument of the
    // call, the call can leave out the argument of each parameter that the candidate
    // declares after those, and each argument can be passed to its parameter.
    //
    const Index argumentCount = arguments.getCount();
    if (callable->parameterScope->bindings.getCount() < argumentCount)
        return nullptr;
    if (!canCallLeaveOutArgumentsFromIndex(function, argumentCount))
        return nullptr;

    // The types of the parameters of a generic function depend on its generic
    // arguments. A generic function whose generic arguments the callee term does not
    // state takes the call at the generic arguments that the arguments of the call
    // imply, when they imply some.
    //
    const Value* callee = candidate;
    if (getContentOfPath(candidate)->contentClass == DeclContentClass::Generic)
    {
        outOutcomeOfInference = inferGenericArguments(context, candidate, arguments, callee);
        if (outOutcomeOfInference != OutcomeOfInference::Inferred)
            return nullptr;
    }

    const Value* funcType = getTypeOfReference(context, callee);
    const ConstArrayView<const Value*> params = getDeclaredParamsOfFuncType(funcType, function);
    for (Index i = 0; i < argumentCount; i++)
    {
        const bool canPassArgument = canPass(
            context,
            arguments[i],
            getTypeOfFuncTypeParam(params[i]),
            getPassingModeOfFuncTypeParam(params[i]));
        if (!canPassArgument)
            return nullptr;
    }
    return callee;
}

/// Could the code of the function of `from` pass the first `parameterCount` parameters
/// of that function on to the function of `to`, as the arguments of a call?
///
/// `from` and `to` are references to functions as the callee term of a call names
/// them, and the function of `from` must declare at least `parameterCount` parameters.
///
bool Checker::canCodePassParametersOn(
    const CheckContext& context,
    const Value* from,
    const Value* to,
    Index parameterCount)
{
    // For the code of its function, a parameter is a place that holds a value of the
    // type of the parameter and allows what the passing mode of the parameter says.
    // The generic parameters of a generic function are types like any other there, so
    // the type of the reference `from` gives the types that the code sees, also when
    // `from` states no generic arguments for a generic function.
    //
    // We describe each parameter as the prepared term that a use of it would be, so
    // that the question is whether the function of `to` is applicable to those terms.
    // The terms stand for no term of the source text and have no expression: the test
    // of applicability reads their kind, their type and their accesses alone.
    //
    const DeclBinding* function = getBindingOfPath(from);
    const Value* funcType = getTypeOfReference(context, from);
    const ConstArrayView<const Value*> params = getDeclaredParamsOfFuncType(funcType, function);
    const auto& parameters = getLeafContent(function)->parameterScope->bindings;
    SLANG_ASSERT(params.getCount() >= parameterCount);

    List<PreparedTerm> parametersAsArguments;
    for (Index i = 0; i < parameterCount; i++)
    {
        PreparedTerm parameter;
        parameter.kind = PreparedTerm::Kind::Place;
        parameter.type = getTypeOfFuncTypeParam(params[i]);
        parameter.accesses = getAccessesOfVariable(parameters[i]);
        parametersAsArguments.add(parameter);
    }

    OutcomeOfInference outcomeOfInference = OutcomeOfInference::Inferred;
    const Value* callee =
        findCalleeForArguments(context, to, parametersAsArguments, outcomeOfInference);
    return callee != nullptr;
}

/// Is `first` a better candidate than `second` for a call with `argumentCount`
/// arguments? `first` and `second` are references to functions as the callee term of
/// the call names them, and each must be applicable to the call.
///
/// A candidate is better than another when it is less general: the code of its
/// function could pass its parameters on to the other function, as the arguments of
/// the call, and the code of the other function could not pass its parameters on to
/// it. `f(a: Int)` is better than `f<T>(a: T)`, because an `Int` can be passed where
/// any type is taken, and a value of the type `T` cannot be passed where an `Int` is
/// taken.
///
bool Checker::isBetterCandidate(
    const CheckContext& context,
    const Value* first,
    const Value* second,
    Index argumentCount)
{
    // A type with an error can be passed to every parameter, and a parameter whose
    // type has an error takes every type, so a comparison with a candidate whose
    // function type has an error says nothing. Such a candidate is neither better nor
    // worse than another, which also keeps "better" an order: without this rule,
    // three candidates with errors could each be better than the next.
    //
    if (doesTypeHaveError(getTypeOfReference(context, first)))
        return false;
    if (doesTypeHaveError(getTypeOfReference(context, second)))
        return false;

    if (!canCodePassParametersOn(context, first, second, argumentCount))
        return false;
    return !canCodePassParametersOn(context, second, first, argumentCount);
}

/// Append to `outCallees` the callee of each candidate of `applicableCandidates` that
/// no other of those candidates is better than, for a call with `argumentCount`
/// arguments. The function appends at least one callee when there is a candidate.
///
void Checker::appendCalleesOfBestCandidates(
    const CheckContext& context,
    const List<ApplicableCandidate>& applicableCandidates,
    Index argumentCount,
    List<const Value*>& outCallees)
{
    const Index countBefore = outCallees.getCount();
    for (const ApplicableCandidate& candidate : applicableCandidates)
    {
        bool isAnotherBetter = false;
        for (const ApplicableCandidate& other : applicableCandidates)
        {
            if (other.named == candidate.named)
                continue;
            if (isBetterCandidate(context, other.named, candidate.named, argumentCount))
            {
                isAnotherBetter = true;
                break;
            }
        }
        if (!isAnotherBetter)
            outCallees.add(candidate.callee);
    }

    // "Better" is an order, so some candidate has no better one.
    //
    const bool hasAppendedCallee = outCallees.getCount() != countBefore;
    SLANG_ASSERT(hasAppendedCallee || applicableCandidates.getCount() == 0);
}

/// Build the call `term` of the function of `callee` with the arguments `arguments`.
/// `instance` computes the instance on which the callee is called when it takes one,
/// and is null when the call gives no instance. `tryTerm` is the `try` term whose
/// operand the call is, or null when the call is the operand of no `try` term.
///
/// The callee must be applicable: each argument can be passed to the parameter that
/// takes it, and the call can leave out the argument of each parameter that the callee
/// declares after those parameters. The call passes the default value of each
/// parameter whose argument it leaves out.
///
/// Returns the call, or the `Try` of the call for a callee that throws, or an error
/// term in the following cases:
///
/// - The callee takes an instance, and the call gives no instance of the type that the
///   callee takes. `buildCall` reports the call.
/// - The type of the instance that the callee takes has an error, which a diagnostic
///   has reported.
/// - The callee throws errors, and the call is the operand of no `try` term, or the
///   errors have nowhere to go. `buildCall` reports the call.
///
PreparedTerm Checker::buildCall(
    const CheckContext& context,
    const CSTTerm* term,
    const Value* callee,
    const List<PreparedTerm>& arguments,
    BodyNode* instance,
    const CSTTryTerm* tryTerm)
{
    // The callee is the reference to the function as the call reaches it, and the type
    // of the function there is its function type at the generic arguments of that
    // reference.
    //
    const DeclBinding* function = getBindingOfPath(callee);
    const Value* funcType = getTypeOfReference(context, callee);
    const ConstArrayView<const Value*> params = getDeclaredParamsOfFuncType(funcType, function);
    SLANG_ASSERT(params.getCount() >= arguments.getCount());

    const SourceRange range = getRangeOfNode(*context.tree, term);
    BodyNode* calleeExpr = createNode(BodyNodeClass::ValueExpr, term);
    calleeExpr->value = callee;
    calleeExpr->type = funcType;

    List<const BodyNode*> children;
    children.add(calleeExpr);

    // A function that is called on an instance takes the instance in its first
    // parameter, before the parameters that take the arguments. The call gives an
    // instance of the type that the function takes when it names the function through
    // an instance, or by its name alone in the body of a member of the same type, which
    // can be the function itself. It gives none when it names the function
    // through its type, as in `S.f()`, or in a body without an instance, and it gives
    // one of another type in the body of a member of a type that is nested in the type
    // of the function.
    //
    if (getInstanceSourceOfCallable(function) == InstanceSource::Receiver)
    {
        const Value* typeOfInstance = getTypeOfInstanceParamOfFuncType(funcType, function);
        if (doesTypeHaveError(typeOfInstance))
            return makeErrorTerm(term);
        if (!instance || instance->type != typeOfInstance)
        {
            diagnose(
                context,
                Diagnostics::NoInstanceInScope{.name = function->name, .location = range});
            return makeErrorTerm(term);
        }
        children.add(instance);
    }

    for (Index i = 0; i < arguments.getCount(); i++)
    {
        children.add(passArgument(
            context,
            arguments[i],
            getTypeOfFuncTypeParam(params[i]),
            getPassingModeOfFuncTypeParam(params[i])));
    }

    // The call leaves out the arguments of the parameters that are left, and passes
    // the default value of each. For each of them, we add a `DefaultValue` node, which
    // names the parameter, whose `Initializer` fact is the expression of the default
    // value. We ask for that fact here, although the node does not hold it, so that a
    // default value that needs itself, as that of `func f(a: Int = f())` does, is
    // reported as a cycle: no code could evaluate it.
    //
    const auto& parameters = getLeafContent(function)->parameterScope->bindings;
    for (Index i = arguments.getCount(); i < params.getCount(); i++)
    {
        requireFact(context.run, Analysis::Initializer, parameters[i]);
        BodyNode* defaultValue = createNode(BodyNodeClass::DefaultValue, term);
        defaultValue->binding = parameters[i];
        defaultValue->type = getTypeOfFuncTypeParam(params[i]);
        children.add(defaultValue);
    }

    BodyNode* call = createNode(BodyNodeClass::Call, term);
    call->type = getResultTypeOfFuncType(funcType);
    setChildren(call, children);

    // A call of a function that throws errors is the operand of a `try` term, which
    // says that the errors go on from where the call stands. A `try` term before a
    // call of any other function is a mistake, and the call is a call all the same.
    //
    const Value* errorType = getErrorTypeOfFuncType(funcType);
    if (!tryTerm)
    {
        if (!errorType)
            return makeValueTerm(term, call);
        diagnose(context, Diagnostics::MustUseTryClauseToCallAThrowFunc{.invoke = range});
        return makeErrorTerm(term);
    }
    const SourceRange rangeOfTry = getRangeOfNode(*context.tree, tryTerm);
    if (!errorType)
    {
        diagnose(
            context,
            Diagnostics::TryInvokeCalleeShouldThrow{
                .callee = String(function->name),
                .expr = rangeOfTry});
        return makeValueTerm(term, call);
    }
    if (!checkDestinationOfError(context, errorType, SourceOfError::Try, rangeOfTry))
        return makeErrorTerm(term);

    BodyNode* tryExpr = createNode(BodyNodeClass::Try, tryTerm);
    tryExpr->type = call->type;
    setChild(tryExpr, call);
    return makeValueTerm(term, tryExpr);
}

bool Checker::checkDestinationOfError(
    const CheckContext& context,
    const Value* errorType,
    SourceOfError source,
    SourceRange range)
{
    // An error type with an error has been reported, and we cannot tell where an error
    // of the type that the code means would go.
    //
    if (doesTypeHaveError(errorType))
        return true;

    // The innermost `do`-`catch` statement with a clause for the error takes it. An
    // error cannot leave a deferred statement, so in a deferred statement only the
    // `do`-`catch` statements of that statement can take the error.
    //
    SLANG_ASSERT(context.body);
    const BodyContext& body = *context.body;
    const Index countAroundDefer = body.innermostDefer.countOfDoCatchesAround;
    for (Index i = body.doCatchesAround.getCount() - 1; i >= countAroundDefer; i--)
    {
        const ErrorsThatDoCatchTakes& errorsTaken = body.doCatchesAround[i];
        if (errorsTaken.takesEveryType)
            return true;
        if (errorsTaken.types.contains(errorType))
            return true;
    }
    if (body.innermostDefer.exists)
    {
        if (source == SourceOfError::Throw)
            diagnose(context, Diagnostics::UncaughtThrowInsideDefer{.stmt = range});
        else
            diagnose(context, Diagnostics::UncaughtTryInsideDefer{.expr = range});
        return false;
    }

    // Any other error leaves the callable, which must throw errors of its type. The
    // initial value of a variable is code of no callable, and throws nothing.
    //
    if (!body.errorType)
    {
        if (source == SourceOfError::Throw)
            diagnose(context, Diagnostics::UncaughtThrowInNonThrowFunc{.stmt = range});
        else
            diagnose(context, Diagnostics::UncaughtTryCallInNonThrowFunc{.expr = range});
        return false;
    }
    if (doesTypeHaveError(body.errorType))
        return true;
    if (body.errorType == errorType)
        return true;

    StringBuilder textOfErrorType;
    appendValue(textOfErrorType, errorType);
    StringBuilder textOfErrorTypeOfCallable;
    appendValue(textOfErrorTypeOfCallable, body.errorType);
    diagnose(
        context,
        Diagnostics::ThrowTypeIncompatibleWithErrorType{
            .throwType = textOfErrorType.produceString(),
            .errorType = textOfErrorTypeOfCallable.produceString(),
            .expr = range});
    return false;
}

/// Get the expression that passes `argument` to a parameter of the type `paramType`
/// with the passing mode `passingMode`. `canPass` must hold for the three.
///
BodyNode* Checker::passArgument(
    const CheckContext& context,
    const PreparedTerm& argument,
    const Value* paramType,
    PassingMode passingMode)
{
    if (!doesPassingModeTakePlace(passingMode))
        return checkTerm(context, argument, paramType);

    // The parameter takes the place itself. `canPass` has shown that the argument is a
    // place that allows what the callee does to it, unless the argument has an error.
    //
    if (argument.kind != PreparedTerm::Kind::Place)
    {
        SLANG_ASSERT(doesTermHaveError(argument));
        return createErrorExpr(argument.syntax);
    }
    return argument.expr;
}

/// Choose the callee of the pending call `pending`, of which a value of the type
/// `expectedType` is expected, or of which no type is expected when `expectedType` is
/// null.
///
PreparedTerm Checker::settlePendingCall(
    const CheckContext& context,
    const PreparedTerm& pending,
    const Value* expectedType)
{
    SLANG_ASSERT(pending.kind == PreparedTerm::Kind::PendingCall);

    // The expected type keeps the candidates that return it, and one such candidate is
    // the callee.
    //
    List<const Value*> candidatesOfExpectedType;
    if (expectedType)
    {
        for (const Value* candidate : pending.candidates)
        {
            const Value* funcType = getTypeOfReference(context, candidate);
            if (getResultTypeOfFuncType(funcType) == expectedType)
                candidatesOfExpectedType.add(candidate);
        }
        if (candidatesOfExpectedType.getCount() == 1)
        {
            return buildCall(
                context,
                pending.syntax,
                candidatesOfExpectedType[0],
                pending.arguments,
                pending.instance,
                pending.tryTerm);
        }
    }

    // Otherwise the defaults decide: the call takes the one candidate whose parameters
    // have the default types of the arguments. That candidate is chosen among the
    // candidates that return the expected type when there are several, and among all
    // the candidates when there is none, so that the caller reports the type that the
    // call has.
    //
    const List<const Value*>& candidates =
        candidatesOfExpectedType.getCount() != 0 ? candidatesOfExpectedType : pending.candidates;
    const Value* callee = pending.candidateOfDefaultTypes;
    if (candidatesOfExpectedType.getCount() != 0)
        callee = findCandidateOfDefaultTypes(context, candidates, pending.arguments);
    if (callee)
    {
        return buildCall(
            context,
            pending.syntax,
            callee,
            pending.arguments,
            pending.instance,
            pending.tryTerm);
    }

    StringBuilder argumentTypes;
    appendTypesOfArguments(context, argumentTypes, pending.arguments);
    Diagnostics::AmbiguousOverloadForNameWithArgs diagnostic{
        .name = pending.name,
        .args = argumentTypes.produceString(),
        .expr = getRangeOfNode(*context.tree, pending.syntax)};
    for (const Value* candidate : candidates)
    {
        StringBuilder signature;
        appendValue(signature, getTypeOfReference(context, candidate));
        diagnostic.candidates.add(Diagnostics::AmbiguousOverloadForNameWithArgs::Candidate{
            .candidateSignature = signature.produceString(),
            .candidate = getRangeToReport(getBindingOfPath(candidate))});
    }
    diagnose(context, diagnostic);
    return makeErrorTerm(pending.syntax);
}

// ## Finishing a Term
//

PreparedTerm Checker::settleTerm(const CheckContext& context, const PreparedTerm& prepared)
{
    switch (prepared.kind)
    {
    case PreparedTerm::Kind::Error:
    case PreparedTerm::Kind::StaticValue:
    case PreparedTerm::Kind::Value:
    case PreparedTerm::Kind::Place:
        return prepared;

    // A literal is the constant of its default type.
    //
    case PreparedTerm::Kind::Literal:
        return makeValueTerm(prepared.syntax, createExprOfLiteral(prepared, prepared.type));

    case PreparedTerm::Kind::PendingCall:
        return settlePendingCall(context, prepared, nullptr);

    // Only a call chooses among the functions of a name, and a function as a value
    // needs a kind of expression that we do not have yet.
    //
    case PreparedTerm::Kind::OverloadSet:
        diagnoseNotSupportedYet(
            context,
            "a function that is used as a value",
            getRangeOfNode(*context.tree, prepared.syntax));
        return makeErrorTerm(prepared.syntax);
    }
    SLANG_UNREACHABLE("a prepared term has no kind");
}

BodyNode* Checker::settleTermAsValue(const CheckContext& context, const PreparedTerm& prepared)
{
    const PreparedTerm settled = settleTerm(context, prepared);
    switch (settled.kind)
    {
    case PreparedTerm::Kind::Error:
        return createErrorExpr(prepared.syntax);

    case PreparedTerm::Kind::Value:
        return settled.expr;

    // A place that is used as a value is read.
    //
    case PreparedTerm::Kind::Place:
        {
            // Every place that the checker makes allows reading.
            //
            SLANG_ASSERT((settled.accesses & Access::Read) != 0);
            BodyNode* read = createNode(BodyNodeClass::Read, prepared.syntax);
            read->type = settled.type;
            setChild(read, settled.expr);
            return read;
        }

    // A type, a module or a generic declaration is no value of the program.
    //
    case PreparedTerm::Kind::StaticValue:
        {
            StringBuilder whatWeGot;
            appendDescriptionOfValue(whatWeGot, settled.value);
            diagnose(
                context,
                Diagnostics::ExpectedAValue{
                    .whatWeGot = whatWeGot.produceString(),
                    .location = getRangeOfNode(*context.tree, prepared.syntax)});
            return createErrorExpr(prepared.syntax);
        }

    default:
        break;
    }
    SLANG_UNREACHABLE("a settled term has a kind that waits for an expected type");
}

BodyNode* Checker::checkTermAsBool(const CheckContext& context, const PreparedTerm& prepared)
{
    return checkTerm(context, prepared, getCoreType("Bool"));
}

BodyNode* Checker::checkTerm(
    const CheckContext& context,
    const PreparedTerm& prepared,
    const Value* expectedType)
{
    // A term with an error has been reported, and so has an expected type with an
    // error: neither gives anything more to report.
    //
    if (prepared.kind == PreparedTerm::Kind::Error)
        return createErrorExpr(prepared.syntax);
    if (doesTypeHaveError(expectedType))
        return settleTermAsValue(context, prepared);

    // A form that waits for an expected type takes that type, when it can.
    //
    BodyNode* expr = nullptr;
    switch (prepared.kind)
    {
    case PreparedTerm::Kind::Literal:
        if (canLiteralHaveType(prepared, expectedType))
            return createExprOfLiteral(prepared, expectedType);
        expr = settleTermAsValue(context, prepared);
        break;

    case PreparedTerm::Kind::PendingCall:
        expr = settleTermAsValue(context, settlePendingCall(context, prepared, expectedType));
        break;

    default:
        expr = settleTermAsValue(context, prepared);
        break;
    }

    if (expr->type == expectedType)
        return expr;

    // A type with an error is the result of a mistake that has been reported, so that
    // it differs from the expected type says nothing more.
    //
    if (doesTypeHaveError(expr->type))
        return createErrorExpr(prepared.syntax);

    StringBuilder expectedText;
    appendValue(expectedText, expectedType);
    StringBuilder actualText;
    appendValue(actualText, expr->type);
    diagnose(
        context,
        Diagnostics::TypeMismatch{
            .expectedType = expectedText.produceString(),
            .actualType = actualText.produceString(),
            .expr = getRangeOfNode(*context.tree, prepared.syntax)});
    return createErrorExpr(prepared.syntax);
}

/// Create the constant of the type `type` that the literal `literal` is. The literal
/// must be able to have that type, as `canLiteralHaveType` tells.
///
BodyNode* Checker::createExprOfLiteral(const PreparedTerm& literal, const Value* type)
{
    SLANG_ASSERT(canLiteralHaveType(literal, type));

    // The literal is the constant of its default type, or an integer literal that is
    // the `Float` with the value of the integer.
    //
    BodyNode* expr = createNode(BodyNodeClass::ValueExpr, literal.syntax);
    expr->type = type;
    expr->value = literal.value;
    if (literal.type != type)
        expr->value = m_values.getFloatValue(type, double(getIntegerOfIntValue(literal.value)));
    return expr;
}

} // namespace SlangRemastered
