// slang-remastered-inference.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"

//
// # Inferring Generic Arguments
//
// A call can name a generic function without stating its generic arguments, as
// `identity(1)` does for `func identity<T>(value: T) -> T`. The call then calls the
// function at the generic arguments that its arguments imply. This file finds those
// generic arguments: `inferGenericArguments` takes the reference to the generic
// function and the arguments of the call, and gives the reference to the function at
// the inferred generic arguments. The code that resolves the call treats that
// reference as it treats a function whose generic arguments the source text states.
//
// The checker handles no conversion between types yet, so a parameter takes an
// argument only when the argument has exactly the type of the parameter, and the value
// table holds one value for each type. The inference is therefore a comparison of
// types, and how it reads an argument depends on whether the argument has a type of
// its own:
//
// - The *declared type* of a parameter is the type that the function states for it,
//   in which the generic parameters of the function stand for types that are not
//   known yet. We *match* the type of an argument with the declared type of its
//   parameter when the argument has a type of its own. The match walks the two types
//   together, and gives each generic parameter the type that stands in its place in
//   the type of the argument. It fails when the two types differ anywhere else, or
//   when a generic parameter would get two types.
// - A literal and a pending call wait for the type that is expected of them. Such an
//   argument gives a generic parameter a type only when the declared type of its
//   parameter is that generic parameter alone, and no argument with a type of its own
//   has given the generic parameter a type. The generic parameter then gets a default
//   type of one of its arguments that wait: the first, in the order of the arguments
//   of the call, that each of those arguments can have. The arguments `1` and `2.5`
//   for one generic parameter therefore make it `Float`.
//
// We infer from the arguments alone: a generic parameter that no argument gives a
// type has no inferred type, and the type that is expected of the call does not help.
//
// The generic parameters of the function stand in a declared type as themselves. The
// type of an argument can mention the same generic parameters, as it does in a generic
// function that calls itself, and they are types like any other there: the match
// looks for the generic parameters of the function in the declared type only.
//
// A declared type can also mention a generic parameter of a declaration around the
// function, as a function of `struct Box<T>` can mention `T`. The reference to the
// function states the argument of such a parameter, as `Box<Int>.make` states `Int`,
// and the match reads the parameter as that argument.
//
// A function with a constraint also takes a witness for the constraint. We find the
// witnesses once each generic parameter has a type, and a function whose constraint
// does not hold for those types is not applicable.
//

namespace SlangRemastered
{

namespace
{

/// The state of the inference of the generic arguments of one generic function.
///
struct Inference
{
    /// The table that holds the values of the compile.
    ///
    ValueTable& values;

    /// The reference to the generic function, which states no generic arguments for
    /// the function itself.
    ///
    const Value* referenceToFunction = nullptr;

    /// The generic parameters of the function.
    ///
    ConstArrayView<const DeclBinding*> genericParameters;

    /// The type that the arguments of the call have given each generic parameter so
    /// far, or null for a generic parameter without one. The list holds one entry for
    /// each generic parameter, in the order of `genericParameters`.
    ///
    List<const Value*> inferredTypes;
};

/// Get the index, among the generic parameters of `inference`, of the generic
/// parameter that `declaredType` is. Returns -1 when `declaredType` is anything but
/// one of those generic parameters alone.
///
Index findIndexOfGenericParameter(const Inference& inference, const Value* declaredType)
{
    if (declaredType->valueClass != ValueClass::DirectDeclRef)
        return -1;
    return inference.genericParameters.indexOf(getBindingOfPath(declaredType));
}

/// Is `declaredType` a witness parameter of the function of `inference` alone?
///
bool isWitnessParameterOfFunction(const Inference& inference, const Value* declaredType)
{
    if (declaredType->valueClass != ValueClass::DirectDeclRef)
        return false;
    const DeclBinding* binding = getBindingOfPath(declaredType);
    if (binding->content->contentClass != DeclContentClass::WitnessParam)
        return false;
    return binding->scope == getContentOfPath(inference.referenceToFunction)->parameterScope;
}

/// Match `type` with `declaredType`. The two are the type of an argument and the
/// declared type of its parameter in the function of `inference`, or a part of that
/// type and the part of that declared type that stands in the same place. Neither may
/// have an error.
///
/// Returns whether the two agree. When they agree, each generic parameter of the
/// function that `declaredType` mentions has the type that stands in its place in
/// `type`. When they do not, the function has given a type to some of those generic
/// parameters, to all of them or to none.
///
bool matchTypeWithDeclaredType(Inference& inference, const Value* type, const Value* declaredType)
{
    // A generic parameter of the function gets the type that stands in its place, and
    // agrees with each later type that is the same type.
    //
    const Index indexOfGenericParameter = findIndexOfGenericParameter(inference, declaredType);
    if (indexOfGenericParameter >= 0)
    {
        const Value*& inferredType = inference.inferredTypes[indexOfGenericParameter];
        if (!inferredType)
            inferredType = type;
        return inferredType == type;
    }

    // A witness parameter of the function stands in a declared type where a type
    // takes a witness, as `Box<T>` does for a struct `Box` that states a constraint.
    // What stands in its place in `type` is the witness that the type of the argument
    // states. We let the two agree, because the match gives the function no witness:
    // `inferGenericArguments` finds the witnesses for the types that the match gives,
    // and the caller then tests each argument against the type of its parameter at
    // those witnesses.
    //
    if (isWitnessParameterOfFunction(inference, declaredType))
        return true;

    // Any other declared type without operands mentions no generic parameter of the
    // function. It can be a generic parameter of a declaration around the function,
    // whose argument the reference to the function states, so we compare what the
    // declared type is at the generic arguments of that reference.
    //
    const Index operandCount = declaredType->operands.getCount();
    if (operandCount == 0)
    {
        const Value* typeOfParameter =
            inference.values.substituteArgumentsOfPath(declaredType, inference.referenceToFunction);
        return typeOfParameter == type;
    }

    // A declared type with operands agrees with a type that has the same head, when
    // each of its operands agrees with the operand of the type in the same place.
    //
    if (!doValuesHaveSameHead(declaredType, type))
        return false;
    for (Index i = 0; i < operandCount; i++)
    {
        const bool doOperandsAgree =
            matchTypeWithDeclaredType(inference, type->operands[i], declaredType->operands[i]);
        if (!doOperandsAgree)
            return false;
    }
    return true;
}

/// Get what the inference of `inference` has found, once the arguments of the call
/// have given the generic parameters every type that they give. `hasMetError` says
/// whether an argument, the declared type of a parameter or a default type had an
/// error that a diagnostic has reported.
///
/// Returns `Inferred` when each generic parameter has a type, and otherwise the
/// outcome that says why one has none.
///
OutcomeOfInference getOutcomeOfInference(const Inference& inference, bool hasMetError)
{
    // A generic parameter that is left without a type keeps the function from being
    // applicable, unless it states a default value, which the language then gives it.
    //
    bool isAnyGenericParameterWithoutType = false;
    bool doesEachOneWithoutTypeStateDefaultValue = true;
    for (Index i = 0; i < inference.genericParameters.getCount(); i++)
    {
        if (inference.inferredTypes[i])
            continue;
        isAnyGenericParameterWithoutType = true;
        if (!doesGenericParameterStateDefaultValue(inference.genericParameters[i]->syntaxNode))
            doesEachOneWithoutTypeStateDefaultValue = false;
    }
    if (!isAnyGenericParameterWithoutType)
        return OutcomeOfInference::Inferred;

    // What we skipped because of its error can be why a generic parameter has no
    // type, so we blame nothing else for it.
    //
    if (hasMetError)
        return OutcomeOfInference::BlockedByError;
    if (doesEachOneWithoutTypeStateDefaultValue)
        return OutcomeOfInference::NeedsDefaultValue;
    return OutcomeOfInference::NotApplicable;
}

} // namespace

OutcomeOfInference Checker::inferGenericArguments(
    const CheckContext& context,
    const Value* candidate,
    const List<PreparedTerm>& arguments,
    const Value*& outSpecialized)
{
    // We infer types only, so we infer nothing for a function for which the checker
    // would not take stated generic arguments.
    //
    const DeclBinding* function = getBindingOfPath(candidate);
    SLANG_ASSERT(function->content->contentClass == DeclContentClass::Generic);
    if (!doesCheckerTakeGenericArgumentsFor(function))
        return OutcomeOfInference::FunctionBeyondInference;

    // The declared types are the parameter types of the fact of `Signature` about the
    // function, which states them with the generic parameters of the function as
    // themselves.
    //
    const Value* funcType = requireFact(context.run, Analysis::Signature, function).value;
    const ConstArrayView<const Value*> params = getDeclaredParamsOfFuncType(funcType, function);
    const Index argumentCount = arguments.getCount();
    SLANG_ASSERT(params.getCount() >= argumentCount);

    Inference inference{m_values, candidate, getDeclaredParamsOfGeneric(function->content)};
    const Index genericParameterCount = inference.genericParameters.getCount();
    for (Index i = 0; i < genericParameterCount; i++)
        inference.inferredTypes.add(nullptr);

    // First, we match each argument that has a type of its own with the declared type
    // of its parameter. For each generic parameter, we also note the arguments that
    // wait for a type and could give the generic parameter one, in the order of the
    // arguments of the call.
    //
    bool hasMetError = false;
    List<List<Index>> waitingArgumentsOfGenericParameters;
    for (Index i = 0; i < genericParameterCount; i++)
        waitingArgumentsOfGenericParameters.add(List<Index>());
    for (Index i = 0; i < argumentCount; i++)
    {
        const PreparedTerm& argument = arguments[i];
        const Value* declaredType = getTypeOfFuncTypeParam(params[i]);

        // An argument with an error rules no function out, and neither does a
        // parameter whose type has an error. Each has been reported, and neither says
        // what a generic parameter is.
        //
        if (doesTermHaveError(argument) || doesTypeHaveError(declaredType))
        {
            hasMetError = true;
            continue;
        }

        switch (argument.kind)
        {
        case PreparedTerm::Kind::Value:
        case PreparedTerm::Kind::Place:
            if (!matchTypeWithDeclaredType(inference, argument.type, declaredType))
                return OutcomeOfInference::NotApplicable;
            break;

        // An argument that waits for a type has no type to match, so it says nothing
        // about a generic parameter that lies inside the declared type of its
        // parameter, as `T` lies inside `Box<T>`. It can give a type only to a
        // declared type that is a generic parameter alone, which then is whatever
        // type the argument has.
        //
        case PreparedTerm::Kind::Literal:
        case PreparedTerm::Kind::PendingCall:
            {
                const Index indexOfGenericParameter =
                    findIndexOfGenericParameter(inference, declaredType);
                if (indexOfGenericParameter >= 0)
                    waitingArgumentsOfGenericParameters[indexOfGenericParameter].add(i);
                break;
            }

        // An overload set and a static value are no values of the program, so no
        // parameter takes one.
        //
        default:
            return OutcomeOfInference::NotApplicable;
        }
    }

    // Then, each generic parameter that is still without a type gets one from its
    // arguments that wait, when they agree on one.
    //
    for (Index i = 0; i < genericParameterCount; i++)
    {
        if (inference.inferredTypes[i])
            continue;
        inference.inferredTypes[i] = findDefaultTypeThatArgumentsShare(
            context,
            arguments,
            params,
            waitingArgumentsOfGenericParameters[i],
            hasMetError);
    }

    const OutcomeOfInference outcome = getOutcomeOfInference(inference, hasMetError);
    if (outcome != OutcomeOfInference::Inferred)
        return outcome;

    // The function at the inferred types also takes a witness for each of its
    // constraints, and it is applicable only when each constraint holds.
    //
    UnmetConstraint unmetConstraint;
    const OutcomeOfSpecialization outcomeOfSpecialization = specializeGenericAtTypes(
        context,
        candidate,
        makeConstArrayView(inference.inferredTypes.getBuffer(), inference.inferredTypes.getCount()),
        outSpecialized,
        unmetConstraint);
    switch (outcomeOfSpecialization)
    {
    case OutcomeOfSpecialization::Specialized:
        return OutcomeOfInference::Inferred;

    case OutcomeOfSpecialization::LacksWitness:
        return OutcomeOfInference::NotApplicable;

    case OutcomeOfSpecialization::BlockedByError:
        return OutcomeOfInference::BlockedByError;
    }
    SLANG_UNREACHABLE("a specialization has no outcome");
}

/// Get the first default type, among those of the arguments at `indicesOfArguments`,
/// that each of those arguments can have. `arguments` are the arguments of a call,
/// `params` are the parameters of the function type of a function that declares a
/// parameter for each argument, and `indicesOfArguments` are indices into
/// `arguments`, in their order, of arguments that wait for a type.
///
/// Returns null when the arguments share no such type, and when there are none. The
/// function sets `outHasMetError` when it meets a default type that has an error,
/// which it skips, and leaves `outHasMetError` as it is otherwise.
///
const Value* Checker::findDefaultTypeThatArgumentsShare(
    const CheckContext& context,
    const List<PreparedTerm>& arguments,
    ConstArrayView<const Value*> params,
    const List<Index>& indicesOfArguments,
    bool& outHasMetError)
{
    for (const Index indexOfArgument : indicesOfArguments)
    {
        // A pending call that its defaults do not decide has no default type. The
        // default type of a pending call can have an error, which the declaration of
        // its callee has reported.
        //
        const Value* defaultType = getDefaultType(context, arguments[indexOfArgument]);
        if (!defaultType)
            continue;
        if (doesTypeHaveError(defaultType))
        {
            outHasMetError = true;
            continue;
        }
        if (canEachArgumentHaveType(context, arguments, params, indicesOfArguments, defaultType))
            return defaultType;
    }
    return nullptr;
}

/// Can each of the arguments at `indicesOfArguments` be passed to its parameter when
/// the type of that parameter is `type`? `arguments`, `params` and
/// `indicesOfArguments` are as `findDefaultTypeThatArgumentsShare` takes them.
///
bool Checker::canEachArgumentHaveType(
    const CheckContext& context,
    const List<PreparedTerm>& arguments,
    ConstArrayView<const Value*> params,
    const List<Index>& indicesOfArguments,
    const Value* type)
{
    for (const Index indexOfArgument : indicesOfArguments)
    {
        const bool canHaveType = canPass(
            context,
            arguments[indexOfArgument],
            type,
            getPassingModeOfFuncTypeParam(params[indexOfArgument]));
        if (!canHaveType)
            return false;
    }
    return true;
}

} // namespace SlangRemastered
