// slang-remastered-inference.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"

//
// # Inferring Generic Arguments
//
// A call can name a generic function without stating its generic arguments, as
// `identity(1)` does for `func identity<T>(value: T) -> T`. The call then calls the
// function at the generic arguments that its arguments imply. This file finds the
// part of those generic arguments that the source text could state:
// `inferGenericArguments` takes the reference to the generic function and the
// arguments of the call, and gives a type for each *declared parameter* of the
// function, which is a generic parameter that its generic parameters clause declares.
// The code that resolves the call builds the reference to the function at those
// types, and treats that reference as it treats a function whose generic arguments
// the source text states.
//
// The checker handles no conversion between types yet, so a parameter takes an
// argument only when the argument has exactly the type of the parameter, and the value
// table holds one value for each type. The inference is therefore a comparison of
// types, and how it reads an argument depends on whether the argument has a type of
// its own:
//
// - The *declared type* of a parameter is the type that the function states for it,
//   in which the declared parameters of the function stand for types that are not
//   known yet. We *match* the type of an argument with the declared type of its
//   parameter when the argument has a type of its own. The match walks the two types
//   together, and gives each declared parameter the type that stands in its place in
//   the type of the argument. It fails when the two types differ anywhere else, or
//   when a declared parameter would get two types.
// - A literal and a pending call wait for the type that is expected of them. Such an
//   argument gives a declared parameter a type only when the declared type of its
//   parameter is that declared parameter alone, and no argument with a type of its own
//   has given the declared parameter a type. The declared parameter then gets a default
//   type of one of its arguments that wait: the first, in the order of the arguments
//   of the call, that each of those arguments can have. The arguments `1` and `2.5`
//   for one declared parameter therefore make it `Float`.
//
// We infer from the arguments alone: a declared parameter that no argument gives a
// type has no inferred type, and the type that is expected of the call does not help.
//
// The declared parameters of the function stand in a declared type as themselves. The
// type of an argument can mention the same declared parameters, as it does in a generic
// function that calls itself, and they are types like any other there: the match
// looks for the declared parameters of the function in the declared type only.
//
// A declared type can also mention a generic parameter of a declaration around the
// function, as a function of `struct Box<T>` can mention `T`. The reference to the
// function states the argument of such a parameter, as `Box<Int>.make` states `Int`,
// and the match reads the parameter as that argument.
//
// A function with a constraint also has a witness parameter for the constraint, which
// stands in a declared type wherever a type takes the witness. The inference gives a
// witness parameter no argument: the code that resolves the call finds the witnesses
// once each declared parameter has a type, and a function whose constraint does not
// hold for those types is not applicable.
//
// A declared type can name an associated type through such a witness parameter, as
// `T.Element` does for `func first<T : IBox>(box: T, fallback: T.Element)`. Which type
// the associated type is depends on the witness, so a declared type that names it
// says nothing about a declared parameter, and the match lets the associated type
// agree with any type. The code that resolves the call tests the argument against the
// type that the associated type is at the witness that this code finds.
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

    /// The reducer that says what a requirement is through a conformance, for the
    /// substitutions of the inference.
    ///
    RequirementReducer& reducer;

    /// The reference to the generic function, which states no generic arguments for
    /// the function itself.
    ///
    const Value* referenceToFunction = nullptr;

    /// The declared parameters of the function.
    ///
    ConstArrayView<const DeclBinding*> declaredParameters;

    /// The type that the arguments of the call have given each declared parameter so
    /// far, or null for a declared parameter without one. The list holds one entry for
    /// each declared parameter, in the order of `declaredParameters`.
    ///
    List<const Value*> inferredTypes;
};

/// Get the index, among the declared parameters of `inference`, of the generic
/// parameter that `declaredType` is. Returns -1 when `declaredType` is anything but
/// one of those declared parameters alone.
///
Index findIndexOfDeclaredParameter(const Inference& inference, const Value* declaredType)
{
    if (declaredType->valueClass != ValueClass::DirectDeclRef)
        return -1;
    return inference.declaredParameters.indexOf(getBindingOfPath(declaredType));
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
/// Returns whether the two agree. When they agree, each declared parameter of the
/// function that `declaredType` mentions has the type that stands in its place in
/// `type`. When they do not, the function has given a type to some of those generic
/// parameters, to all of them or to none.
///
bool matchTypeWithDeclaredType(Inference& inference, const Value* type, const Value* declaredType)
{
    // A declared parameter of the function gets the type that stands in its place, and
    // agrees with each later type that is the same type.
    //
    const Index indexOfDeclaredParameter = findIndexOfDeclaredParameter(inference, declaredType);
    if (indexOfDeclaredParameter >= 0)
    {
        const Value*& inferredType = inference.inferredTypes[indexOfDeclaredParameter];
        if (!inferredType)
            inferredType = type;
        return inferredType == type;
    }

    // A witness parameter of the function stands in a declared type where a type
    // takes a witness, as `Box<T>` does for a struct `Box` that states a constraint.
    // What stands in its place in `type` is the witness that the type of the argument
    // states. We let the two agree, because the match gives the function no witness:
    // the caller of `inferGenericArguments` finds the witnesses for the types that
    // the match gives, and then tests each argument against the type of its parameter
    // at those witnesses.
    //
    if (isWitnessParameterOfFunction(inference, declaredType))
        return true;

    // A requirement through a witness is an associated type, or the witness of a
    // conformance requirement where a type takes a witness. When the witness
    // parameter at the root of its witness is one of the function, it is whatever
    // satisfies the requirement for the witness that the caller of
    // `inferGenericArguments` finds, so we let it agree with anything, as we do for
    // the witness parameter itself. Any other witness parameter belongs to a
    // declaration around the function. The reference to the function states the
    // generic arguments of that declaration, which settle what satisfies the
    // requirement, so we compare what the declared type is at the generic arguments
    // of that reference.
    //
    if (declaredType->valueClass == ValueClass::DynamicMemberRef)
    {
        const Value* rootWitness = getRootOfAbstractWitness(getBaseOfPath(declaredType));
        if (isWitnessParameterOfFunction(inference, rootWitness))
            return true;
        const Value* typeOfParameter = inference.values.substituteArgumentsOfPath(
            declaredType,
            inference.referenceToFunction,
            inference.reducer);

        // The reference can give the witness a conformance of a struct that does not
        // satisfy the requirement, which a diagnostic has reported. The type of the
        // parameter then has an error, and such a type rules no candidate out.
        //
        if (doesTypeHaveError(typeOfParameter))
            return true;
        return typeOfParameter == type;
    }

    // Any other declared type without operands mentions no generic parameter of the
    // function. It can be a generic parameter of a declaration around the function,
    // whose argument the reference to the function states, so we compare what the
    // declared type is at the generic arguments of that reference.
    //
    const Index operandCount = declaredType->operands.getCount();
    if (operandCount == 0)
    {
        const Value* typeOfParameter = inference.values.substituteArgumentsOfPath(
            declaredType,
            inference.referenceToFunction,
            inference.reducer);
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
/// have given the declared parameters every type that they give. `hasMetError` says
/// whether an argument, the declared type of a parameter or a default type had an
/// error that a diagnostic has reported.
///
/// Returns `Inferred` when each declared parameter has a type, and otherwise the
/// outcome that says why one has none.
///
OutcomeOfInference getOutcomeOfInference(const Inference& inference, bool hasMetError)
{
    // A declared parameter that is left without a type keeps the function from being
    // applicable, unless it states a default value, which the language then gives it.
    //
    bool isAnyDeclaredParameterWithoutType = false;
    bool doesEachOneWithoutTypeStateDefaultValue = true;
    for (Index i = 0; i < inference.declaredParameters.getCount(); i++)
    {
        if (inference.inferredTypes[i])
            continue;
        isAnyDeclaredParameterWithoutType = true;
        if (!doesGenericParameterStateDefaultValue(inference.declaredParameters[i]->syntaxNode))
            doesEachOneWithoutTypeStateDefaultValue = false;
    }
    if (!isAnyDeclaredParameterWithoutType)
        return OutcomeOfInference::Inferred;

    // What we skipped because of its error can be why a declared parameter has no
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
    List<const Value*>& outInferredTypes)
{
    // We infer nothing for a function for which the checker would not take stated
    // generic arguments. A `where` clause whose proposition is no conformance
    // proposition states something that the checker does not read, so it could not
    // tell whether the function is applicable at the types that it infers. Nor do we
    // infer anything for a function with a value parameter: an argument for such a
    // parameter is no type, and we infer types only.
    //
    const DeclBinding* function = getBindingOfPath(candidate);
    SLANG_ASSERT(function->content->contentClass == DeclContentClass::Generic);
    if (!doesCheckerTakeGenericArgumentsFor(function))
        return OutcomeOfInference::FunctionBeyondInference;
    for (const DeclBinding* parameter : getDeclaredParamsOfGeneric(function->content))
    {
        if (parameter->content->contentClass == DeclContentClass::GenericValueParam)
            return OutcomeOfInference::FunctionBeyondInference;
    }

    // The declared types are the parameter types of the fact of `Signature` about the
    // function, which states them with the declared parameters of the function as
    // themselves.
    //
    const Value* funcType = requireFact(context.run, Analysis::Signature, function).value;
    const ConstArrayView<const Value*> params = getDeclaredParamsOfFuncType(funcType, function);
    const Index argumentCount = arguments.getCount();
    SLANG_ASSERT(params.getCount() >= argumentCount);

    RequirementReducerOfChecker reducer(*this, context);
    Inference inference{
        m_values,
        reducer,
        candidate,
        getDeclaredParamsOfGeneric(function->content)};
    const Index declaredParameterCount = inference.declaredParameters.getCount();
    for (Index i = 0; i < declaredParameterCount; i++)
        inference.inferredTypes.add(nullptr);

    // First, we match each argument that has a type of its own with the declared type
    // of its parameter. For each declared parameter, we also note the arguments that
    // wait for a type and could give the declared parameter one, in the order of the
    // arguments of the call.
    //
    bool hasMetError = false;
    List<List<Index>> waitingArgumentsOfDeclaredParameters;
    for (Index i = 0; i < declaredParameterCount; i++)
        waitingArgumentsOfDeclaredParameters.add(List<Index>());
    for (Index i = 0; i < argumentCount; i++)
    {
        const PreparedTerm& argument = arguments[i];
        const Value* declaredType = getTypeOfFuncTypeParam(params[i]);

        // An argument with an error rules no function out, and neither does a
        // parameter whose type has an error. Each has been reported, and neither says
        // what a declared parameter is.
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
        // about a declared parameter that lies inside the declared type of its
        // parameter, as `T` lies inside `Box<T>`. It can give a type only to a
        // declared type that is a declared parameter alone, which then is whatever
        // type the argument has.
        //
        case PreparedTerm::Kind::Literal:
        case PreparedTerm::Kind::PendingCall:
            {
                const Index indexOfDeclaredParameter =
                    findIndexOfDeclaredParameter(inference, declaredType);
                if (indexOfDeclaredParameter >= 0)
                    waitingArgumentsOfDeclaredParameters[indexOfDeclaredParameter].add(i);
                break;
            }

        // An overload set and a static value are no values of the program, so no
        // parameter takes one.
        //
        default:
            return OutcomeOfInference::NotApplicable;
        }
    }

    // Then, each declared parameter that is still without a type gets one from its
    // arguments that wait, when they agree on one.
    //
    for (Index i = 0; i < declaredParameterCount; i++)
    {
        if (inference.inferredTypes[i])
            continue;
        inference.inferredTypes[i] = findDefaultTypeThatArgumentsShare(
            context,
            arguments,
            params,
            waitingArgumentsOfDeclaredParameters[i],
            hasMetError);
    }

    const OutcomeOfInference outcome = getOutcomeOfInference(inference, hasMetError);
    if (outcome != OutcomeOfInference::Inferred)
        return outcome;
    outInferredTypes.addRange(inference.inferredTypes);
    return OutcomeOfInference::Inferred;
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
