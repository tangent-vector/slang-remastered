// slang-remastered-inference.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"

//
// # Inferring Generic Arguments
//
// A call can name a generic function without stating its generic arguments, as
// `identity(1)` does for `func identity<T>(value: T) -> T`. The language then takes
// the function at the generic arguments that the call implies. This file finds those
// arguments: `inferGenericArguments` takes the reference to the generic function and
// the arguments of the call, and gives the reference to the function at the inferred
// generic arguments. The code that resolves the call treats that reference as it
// treats a function whose generic arguments the source text states.
//
// Two types are the same type exactly when they are the same value, because the
// checker handles no conversion between types yet. A generic parameter must therefore
// be exactly the type that an argument has, and the inference needs no more than a
// comparison of the type of each parameter with the type of its argument:
//
// - The type that the function declares for a parameter is a *pattern*: a type in
//   which the generic parameters of the function stand for types that are not known
//   yet. We *match* the type of an argument with the pattern of its parameter when
//   the argument has a type of its own. The match walks the two types together, and
//   gives each generic parameter the type that stands in its place in the type of the
//   argument. It fails when the two types differ anywhere else, or when a generic
//   parameter would get two types.
// - A literal and a pending call wait for the type that is expected of them. Such an
//   argument gives a generic parameter a type only when the pattern of its parameter
//   is that generic parameter alone, and no argument with a type of its own has given
//   the generic parameter a type. The generic parameter then takes the first default
//   type, among those of its arguments that wait, that each of them can have. The
//   arguments `1` and `2.5` for one generic parameter therefore make it `Float`.
//
// We infer from the arguments alone: a generic parameter that no argument gives a
// type has no inferred type, and the type that is expected of the call does not help.
//
// The generic parameters of the function stand in a pattern as themselves. The type
// of an argument can mention the same generic parameters, as it does in a generic
// function that calls itself, and they are types like any other there: the match
// looks for the generic parameters of the function in the pattern only.
//
// A pattern can also mention a generic parameter of a declaration around the
// function, as a function of `struct Box<T>` can mention `T`. The reference to the
// function states the argument of such a parameter, as `Box<Int>.make` states `Int`,
// and the match takes the parameter as that argument.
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
    const Value* function = nullptr;

    /// The generic parameters of the function.
    ///
    ConstArrayView<const DeclBinding*> genericParameters;

    /// The type that the arguments of the call have given each generic parameter so
    /// far, or null for a generic parameter without one. The list holds one entry for
    /// each generic parameter, in the order of `genericParameters`.
    ///
    List<const Value*> inferredTypes;
};

/// An argument of a call that waits for the type that is expected of it, and whose
/// parameter has a generic parameter alone as its pattern.
///
struct WaitingArgument
{
    /// The index of the argument among the arguments of the call.
    ///
    Index indexOfArgument = 0;

    /// The index of the generic parameter among the generic parameters of the
    /// function.
    ///
    Index indexOfGenericParameter = 0;
};

/// Get the index, among the generic parameters of `inference`, of the generic
/// parameter that `pattern` is, or -1 when `pattern` is no such generic parameter
/// alone.
///
Index findIndexOfGenericParameter(const Inference& inference, const Value* pattern)
{
    if (pattern->valueClass != ValueClass::DirectDeclRef)
        return -1;
    return inference.genericParameters.indexOf(getBindingOfPath(pattern));
}

/// Match `type` with `pattern`. The two are the type of an argument and the pattern
/// of its parameter in the function of `inference`, or a part of that pattern and the
/// part of that type that stands in the same place. Neither may have an error.
///
/// Returns whether the two agree. Each generic parameter of the function that
/// `pattern` mentions, and that has no inferred type yet, gets the type that stands
/// in its place in `type`, also when the two do not agree.
///
bool matchTypeWithPattern(Inference& inference, const Value* pattern, const Value* type)
{
    // A generic parameter of the function takes the type that stands in its place,
    // and agrees with each later type that is the same type.
    //
    const Index indexOfGenericParameter = findIndexOfGenericParameter(inference, pattern);
    if (indexOfGenericParameter >= 0)
    {
        const Value*& inferredType = inference.inferredTypes[indexOfGenericParameter];
        if (!inferredType)
            inferredType = type;
        return inferredType == type;
    }

    // A pattern without operands mentions no generic parameter of the function. It
    // can be a generic parameter of a declaration around the function, whose argument
    // the reference to the function states, so we compare what the pattern is at the
    // generic arguments of that reference.
    //
    const Index operandCount = pattern->operands.getCount();
    if (operandCount == 0)
        return inference.values.substituteArgumentsOfPath(pattern, inference.function) == type;

    // Any other pattern agrees with a type that has the same head, when each operand
    // of the pattern agrees with the operand of the type in the same place.
    //
    if (!doValuesHaveSameHead(pattern, type))
        return false;
    for (Index i = 0; i < operandCount; i++)
    {
        if (!matchTypeWithPattern(inference, pattern->operands[i], type->operands[i]))
            return false;
    }
    return true;
}

} // namespace

OutcomeOfInference Checker::inferGenericArguments(
    const CheckContext& context,
    const Value* candidate,
    const List<PreparedTerm>& arguments,
    const Value*& outSpecialized)
{
    // We infer types only, and we cannot test a constraint yet, so we infer nothing
    // for a function for which the checker would not take stated generic arguments.
    //
    const DeclBinding* function = getBindingOfPath(candidate);
    SLANG_ASSERT(function->content->contentClass == DeclContentClass::Generic);
    if (!doesCheckerTakeGenericArgumentsFor(function))
        return OutcomeOfInference::FunctionBeyondInference;

    // The patterns are the parameter types of the fact of `Signature` about the
    // function, which states them with the generic parameters of the function as
    // themselves.
    //
    const Value* funcType = requireFact(context.run, Analysis::Signature, function).value;
    const ConstArrayView<const Value*> params = getDeclaredParamsOfFuncType(funcType, function);
    const Index argumentCount = arguments.getCount();
    SLANG_ASSERT(params.getCount() >= argumentCount);

    Inference inference{m_values, candidate, function->content->parameterScope->bindings};
    const Index genericParameterCount = inference.genericParameters.getCount();
    for (Index i = 0; i < genericParameterCount; i++)
        inference.inferredTypes.add(nullptr);

    // First, we match each argument that has a type of its own with the pattern of
    // its parameter, and note each argument that waits for a type and could give one
    // to a generic parameter.
    //
    bool hasMetError = false;
    List<WaitingArgument> waitingArguments;
    for (Index i = 0; i < argumentCount; i++)
    {
        const PreparedTerm& argument = arguments[i];
        const Value* pattern = getTypeOfFuncTypeParam(params[i]);

        // An argument with an error rules no function out, and neither does a
        // parameter whose type has an error. Each has been reported, and neither says
        // what a generic parameter is.
        //
        if (doesTermHaveError(argument) || doesTypeHaveError(pattern))
        {
            hasMetError = true;
            continue;
        }

        switch (argument.kind)
        {
        case PreparedTerm::Kind::Value:
        case PreparedTerm::Kind::Place:
            if (!matchTypeWithPattern(inference, pattern, argument.type))
                return OutcomeOfInference::NotApplicable;
            break;

        // An argument that waits for a type can have the type of its parameter only
        // when that type is known. It is known after the inference for every pattern
        // but a generic parameter alone that the other arguments leave without a
        // type, and the caller tests the argument against it.
        //
        case PreparedTerm::Kind::Literal:
        case PreparedTerm::Kind::PendingCall:
            {
                const Index indexOfGenericParameter =
                    findIndexOfGenericParameter(inference, pattern);
                if (indexOfGenericParameter >= 0)
                    waitingArguments.add(WaitingArgument{i, indexOfGenericParameter});
                break;
            }

        // An overload set and a static value are no values of the program, so no
        // parameter takes one.
        //
        default:
            return OutcomeOfInference::NotApplicable;
        }
    }

    // Then, each generic parameter that is still without a type takes the first
    // default type, among those of its arguments that wait, that each of those
    // arguments can have.
    //
    for (const WaitingArgument& waiting : waitingArguments)
    {
        const Value*& inferredType = inference.inferredTypes[waiting.indexOfGenericParameter];
        if (inferredType)
            continue;

        // A pending call that its defaults do not decide has no default type. The
        // default type of a pending call can have an error, which the declaration of
        // its callee has reported.
        //
        const Value* defaultType = getDefaultType(context, arguments[waiting.indexOfArgument]);
        if (!defaultType)
            continue;
        if (doesTypeHaveError(defaultType))
        {
            hasMetError = true;
            continue;
        }

        bool canEveryWaitingArgumentHaveType = true;
        for (const WaitingArgument& other : waitingArguments)
        {
            if (other.indexOfGenericParameter != waiting.indexOfGenericParameter)
                continue;
            const Index indexOfOther = other.indexOfArgument;
            const bool canHaveType = canPass(
                context,
                arguments[indexOfOther],
                defaultType,
                getPassingModeOfFuncTypeParam(params[indexOfOther]));
            if (!canHaveType)
            {
                canEveryWaitingArgumentHaveType = false;
                break;
            }
        }
        if (canEveryWaitingArgumentHaveType)
            inferredType = defaultType;
    }

    // A generic parameter that is left without a type keeps the function from taking
    // the call, unless it states a default value, which the language then gives it.
    // An error that we met can be why the generic parameter has no type, so we blame
    // nothing else for it.
    //
    bool isAnyGenericParameterWithoutType = false;
    bool doesEachOneWithoutTypeStateDefaultValue = true;
    for (Index i = 0; i < genericParameterCount; i++)
    {
        if (inference.inferredTypes[i])
            continue;
        isAnyGenericParameterWithoutType = true;
        if (!doesGenericParameterStateDefaultValue(inference.genericParameters[i]->syntaxNode))
            doesEachOneWithoutTypeStateDefaultValue = false;
    }
    if (isAnyGenericParameterWithoutType)
    {
        if (hasMetError)
            return OutcomeOfInference::BlockedByError;
        if (doesEachOneWithoutTypeStateDefaultValue)
            return OutcomeOfInference::NeedsDefaultValue;
        return OutcomeOfInference::NotApplicable;
    }

    outSpecialized = m_values.getSpecializedValue(
        candidate,
        makeConstArrayView(
            inference.inferredTypes.getBuffer(),
            inference.inferredTypes.getCount()));
    return OutcomeOfInference::Inferred;
}

} // namespace SlangRemastered
