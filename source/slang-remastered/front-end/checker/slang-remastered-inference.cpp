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
// arguments of the call, and gives a generic argument for each *declared parameter*
// of the function, which is a generic parameter that its generic parameters clause
// declares. The generic argument of a type parameter is a type, and that of a value
// parameter is a compile-time value. The code that resolves the call builds the
// reference to the function at those generic arguments, and treats that reference as
// it treats a function whose generic arguments the source text states.
//
// The checker handles no conversion between types yet, so a parameter takes an
// argument only when the argument has exactly the type of the parameter, and the value
// table holds one value for each type. The inference is therefore a comparison of
// values, and how it reads an argument depends on whether the argument has a type of
// its own:
//
// - The *declared type* of a parameter is the type that the function states for it,
//   in which the declared parameters of the function stand for generic arguments that
//   are not known yet. We *match* the type of an argument with the declared type of
//   its parameter when the argument has a type of its own. The match walks the two
//   types together, and gives each declared parameter what stands in its place in the
//   type of the argument. That is a type for a type parameter. For a value parameter,
//   it is the compile-time value that the type of the argument states there: an
//   argument of the type `Fixed<3>` for a parameter of the declared type `Fixed<N>`
//   makes the value parameter `N` the value `3`. The match fails when the two types
//   differ anywhere else, or when a declared parameter would get two generic
//   arguments that differ.
// - A literal and a pending call wait for the type that is expected of them. Such an
//   argument gives a declared parameter a type only when the declared type of its
//   parameter is that declared parameter alone, and no argument with a type of its own
//   has given the declared parameter a type. The declared parameter then gets a default
//   type of one of its arguments that wait: the first, in the order of the arguments
//   of the call, that each of those arguments can have. The arguments `1` and `2.5`
//   for one declared parameter therefore make it `Float`. Of the declared parameters,
//   only a type parameter can be the whole declared type of a parameter, so a value
//   parameter gets its generic argument from a match alone.
//
// We infer from the arguments alone: a declared parameter that no argument of the
// call gives a generic argument has no inferred one, and the type that is expected of
// the call does not help.
//
// The declared parameters of the function stand in a declared type as themselves. The
// type of an argument can mention the same declared parameters, as it does in a generic
// function that calls itself, and they are types and compile-time values like any
// other there: the match looks for the declared parameters of the function in the
// declared type only.
//
// A declared type can also mention a generic parameter of a declaration around the
// function, as a function of `struct Box<T>` can mention `T`. The reference to the
// function states the argument of such a parameter, as `Box<Int>.make` states `Int`,
// and the match reads the parameter as that argument.
//
// A function with a constraint also has a witness parameter for the constraint, which
// stands in a declared type wherever a type takes the witness. The inference gives a
// witness parameter no argument: the code that resolves the call finds the witnesses
// once each declared parameter has a generic argument, and a function whose
// constraint does not hold for those generic arguments is not applicable.
//
// A declared type can name an associated type through such a witness parameter, as
// `T.Element` does for `func first<T : IBox>(box: T, fallback: T.Element)`. Which type
// the associated type is depends on the witness, so a declared type that names it
// says nothing about a declared parameter, and the match lets the associated type
// agree with any type. The code that resolves the call tests the argument against the
// type that the associated type is at the witness that this code finds.
//
// A generic extension has declared parameters as well, and the type that it extends is
// a declared type: it states, in terms of those parameters, which types the extension
// extends. `matchTypeWithExtendedTypeOfGenericExtension` matches a type with it, and
// gives each declared parameter of the extension what stands in its place in the type.
// What this comment says about a declared type of a function holds for the extended
// type of an extension as well, with the extension in the place of the function, and
// with the code that looks for the extensions of a type in the place of the code that
// resolves a call.
//

namespace SlangRemastered
{

namespace
{

/// The state of the inference of the generic arguments of one generic declaration: a
/// generic function, whose generic arguments the arguments of a call imply, or a
/// generic extension, whose generic arguments a type that it extends implies.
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

    /// The reference to the generic declaration, which states no generic arguments for
    /// the declaration itself.
    ///
    const Value* referenceToDeclaration = nullptr;

    /// The declared parameters of the declaration.
    ///
    ConstArrayView<const DeclBinding*> declaredParameters;

    /// The generic argument that the inference has given each declared parameter so
    /// far, or null for a declared parameter without one. The list holds one entry for
    /// each declared parameter, in the order of `declaredParameters`.
    ///
    List<const Value*> inferredArguments;
};

///
/// A *part* of a type is the type itself, or what stands in it at any depth: a type,
/// a compile-time value that a type states as the generic argument of a value
/// parameter, or a witness that a type states.
///

/// Get the index, among the declared parameters of `inference`, of the generic
/// parameter that `partOfDeclaredType` is. Returns -1 when `partOfDeclaredType` is
/// anything but one of those declared parameters alone.
///
Index findIndexOfDeclaredParameter(const Inference& inference, const Value* partOfDeclaredType)
{
    if (partOfDeclaredType->valueClass != ValueClass::DirectDeclRef)
        return -1;
    return inference.declaredParameters.indexOf(getBindingOfPath(partOfDeclaredType));
}

/// Is `partOfDeclaredType` a witness parameter of the declaration of `inference` alone?
///
bool isWitnessParameterOfDeclaration(const Inference& inference, const Value* partOfDeclaredType)
{
    if (partOfDeclaredType->valueClass != ValueClass::DirectDeclRef)
        return false;
    const DeclBinding* binding = getBindingOfPath(partOfDeclaredType);
    if (binding->content->contentClass != DeclContentClass::WitnessParam)
        return false;
    return binding->scope == getContentOfPath(inference.referenceToDeclaration)->parameterScope;
}

/// Match `partOfType` with `partOfDeclaredType`. The two are a type and a declared type
/// of the declaration of `inference`, or the parts of those two types that stand in the
/// same place. For a function, they are the type of an argument and the declared type
/// of its parameter, and for an extension, a type and the extended type. Neither may
/// have an error.
///
/// Returns whether the two agree. When they agree, each declared parameter of the
/// declaration that `partOfDeclaredType` mentions has, as its generic argument, what
/// stands in its place in `partOfType`. When they do not, the function has given a
/// generic argument to some of those declared parameters, to all of them or to none.
///
bool matchPartOfTypeWithPartOfDeclaredType(
    Inference& inference,
    const Value* partOfType,
    const Value* partOfDeclaredType)
{
    // A declared parameter of the declaration gets what stands in its place as its
    // generic argument, and agrees with whatever stands in its place later when that is
    // the same value. What stands in the place of a type parameter is a type. What
    // stands in the place of a value parameter is a compile-time value of its type: a
    // value parameter is no type, so a declared type without an error holds one only as
    // the generic argument of a value parameter of some generic declaration, and we
    // reach that generic argument only once we have found that the type holds a
    // reference to the same declaration there.
    //
    const Index indexOfDeclaredParameter =
        findIndexOfDeclaredParameter(inference, partOfDeclaredType);
    if (indexOfDeclaredParameter >= 0)
    {
        const Value*& inferredArgument = inference.inferredArguments[indexOfDeclaredParameter];
        if (!inferredArgument)
            inferredArgument = partOfType;
        return inferredArgument == partOfType;
    }

    // A witness parameter of the declaration stands in a declared type where a type
    // takes a witness, as `Box<T>` does for a struct `Box` that states a constraint.
    // What stands in its place in the type is the witness that this type states. We let
    // the two agree, because the match gives the declaration no witness: the code that
    // uses the match finds the witnesses for the generic arguments that the match
    // gives, and then tests the type against the declared type at those witnesses.
    //
    if (isWitnessParameterOfDeclaration(inference, partOfDeclaredType))
        return true;

    // An implied witness stands in a declared type where a type takes a witness as
    // well, as the witness that `S` conforms to `I` does in `V<S>`, for
    // `struct V<T : I>` and a struct `S` whose only stated conformance is to an
    // interface with the base `I`. It proves a proposition about the types that stand
    // beside it, which the match compares, so the witness says nothing more about a
    // declared parameter. We let it agree with what stands in its place, as we do
    // for a witness parameter, and leave the test of the witnesses to the code that
    // uses the match.
    //
    if (isImpliedWitness(partOfDeclaredType))
        return true;

    // Any other requirement through a witness goes through an abstract witness. It is
    // an associated type, or the witness of a conformance requirement where a type
    // takes a witness. When the witness parameter at the root of its witness is one of
    // the declaration, it is whatever satisfies the requirement for the witness that
    // the code which uses the match finds, so we let it agree with anything, as we do
    // for the witness parameter itself. Any other witness parameter belongs to a
    // declaration around the declaration of `inference`. The reference to the
    // declaration of `inference` states the generic arguments of the declaration around
    // it, which settle what satisfies the requirement, so we compare what the part of
    // the declared type is at the generic arguments of that reference.
    //
    if (partOfDeclaredType->valueClass == ValueClass::DynamicMemberRef)
    {
        const Value* rootWitness = getRootOfAbstractWitness(getBaseOfPath(partOfDeclaredType));
        if (isWitnessParameterOfDeclaration(inference, rootWitness))
            return true;
        const Value* partAtArgumentsOfReference = inference.values.substituteArgumentsOfPath(
            partOfDeclaredType,
            inference.referenceToDeclaration,
            inference.reducer);

        // The reference can give the witness a conformance of a nominal type that
        // does not satisfy the requirement, which a diagnostic has reported. The part
        // of the declared type then has an error at those arguments, and such a part
        // rules nothing out.
        //
        if (doesTypeHaveError(partAtArgumentsOfReference))
            return true;
        return partAtArgumentsOfReference == partOfType;
    }

    // Any other part of a declared type without operands mentions no generic
    // parameter of the declaration. It can be a generic parameter of a declaration
    // around that one, whose argument the reference to the declaration states, so we
    // compare what the part is at the generic arguments of that reference.
    //
    const Index operandCount = partOfDeclaredType->operands.getCount();
    if (operandCount == 0)
    {
        const Value* partAtArgumentsOfReference = inference.values.substituteArgumentsOfPath(
            partOfDeclaredType,
            inference.referenceToDeclaration,
            inference.reducer);
        return partAtArgumentsOfReference == partOfType;
    }

    // A part of a declared type with operands agrees with a part of a type that has
    // the same head, when each of its operands agrees with the operand in the same
    // place.
    //
    if (!doValuesHaveSameHead(partOfDeclaredType, partOfType))
        return false;
    for (Index i = 0; i < operandCount; i++)
    {
        const bool doOperandsAgree = matchPartOfTypeWithPartOfDeclaredType(
            inference,
            partOfType->operands[i],
            partOfDeclaredType->operands[i]);
        if (!doOperandsAgree)
            return false;
    }
    return true;
}

/// Get what the inference of `inference` has found, once the arguments of the call
/// have given the declared parameters every generic argument that they give.
/// `hasMetError` says whether an argument, the declared type of a parameter or a
/// default type had an error that a diagnostic has reported.
///
/// Returns `Inferred` when each declared parameter has a generic argument, and
/// otherwise the outcome that says why one has none.
///
OutcomeOfInference getOutcomeOfInference(const Inference& inference, bool hasMetError)
{
    // A declared parameter that is left without a generic argument keeps the function
    // from being applicable, unless it states a default value, which the language then
    // gives it.
    //
    bool isAnyDeclaredParameterWithoutArgument = false;
    bool doesEachOneWithoutArgumentStateDefaultValue = true;
    for (Index i = 0; i < inference.declaredParameters.getCount(); i++)
    {
        if (inference.inferredArguments[i])
            continue;
        isAnyDeclaredParameterWithoutArgument = true;
        if (!doesGenericParameterStateDefaultValue(inference.declaredParameters[i]->syntaxNode))
            doesEachOneWithoutArgumentStateDefaultValue = false;
    }
    if (!isAnyDeclaredParameterWithoutArgument)
        return OutcomeOfInference::Inferred;

    // What we skipped because of its error can be why a declared parameter has no
    // generic argument, so we blame nothing else for it.
    //
    if (hasMetError)
        return OutcomeOfInference::BlockedByError;
    if (doesEachOneWithoutArgumentStateDefaultValue)
        return OutcomeOfInference::NeedsDefaultValue;
    return OutcomeOfInference::NotApplicable;
}

} // namespace

OutcomeOfInference Checker::inferGenericArguments(
    const CheckContext& context,
    const Value* candidate,
    const List<PreparedTerm>& arguments,
    List<const Value*>& outInferredArguments)
{
    // We infer nothing for a function for which the checker would not take stated
    // generic arguments. A `where` clause whose proposition is no conformance
    // proposition states something that the checker does not read, so it could not
    // tell whether the function is applicable at the generic arguments that it infers.
    //
    const DeclBinding* function = getBindingOfPath(candidate);
    SLANG_ASSERT(function->content->contentClass == DeclContentClass::Generic);
    if (!doesCheckerTakeGenericArgumentsFor(function))
        return OutcomeOfInference::FunctionBeyondInference;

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
        inference.inferredArguments.add(nullptr);

    // First, we match each argument that has a type of its own with the declared type
    // of its parameter. For each declared parameter, we also note the arguments that
    // wait for a type and could give the declared parameter one, in the order of the
    // arguments of the call. Only a type parameter can have such an argument, because
    // a value parameter is no type, so it is the declared type of no parameter.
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
            if (!matchPartOfTypeWithPartOfDeclaredType(inference, argument.type, declaredType))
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

    // Then, each declared parameter that is still without a generic argument gets a
    // type from its arguments that wait, when they agree on one.
    //
    for (Index i = 0; i < declaredParameterCount; i++)
    {
        if (inference.inferredArguments[i])
            continue;
        inference.inferredArguments[i] = findDefaultTypeThatArgumentsShare(
            context,
            arguments,
            params,
            waitingArgumentsOfDeclaredParameters[i],
            hasMetError);
    }

    const OutcomeOfInference outcome = getOutcomeOfInference(inference, hasMetError);
    if (outcome != OutcomeOfInference::Inferred)
        return outcome;
    outInferredArguments.addRange(inference.inferredArguments);
    return OutcomeOfInference::Inferred;
}

bool Checker::matchTypeWithExtendedTypeOfGenericExtension(
    const CheckContext& context,
    const DeclBinding* extension,
    const Value* extendedType,
    const Value* type,
    List<const Value*>& outDeclaredArguments)
{
    // The extended type is the one declared type of an extension, and the reference to
    // the extension from inside it states no generic arguments for the extension
    // itself.
    //
    SLANG_ASSERT(extension->content->contentClass == DeclContentClass::Generic);
    RequirementReducerOfChecker reducer(*this, context);
    Inference inference{
        m_values,
        reducer,
        getReferenceFromInside(context, extension),
        getDeclaredParamsOfGeneric(extension->content)};
    for (Index i = 0; i < inference.declaredParameters.getCount(); i++)
        inference.inferredArguments.add(nullptr);
    if (!matchPartOfTypeWithPartOfDeclaredType(inference, type, extendedType))
        return false;
    outDeclaredArguments.addRange(inference.inferredArguments);
    return true;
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
