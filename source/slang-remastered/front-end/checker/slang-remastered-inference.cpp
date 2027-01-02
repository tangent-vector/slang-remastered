// slang-remastered-inference.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"

//
// # Inferring Generic Arguments
//
// The source text can use a generic declaration without stating its generic arguments,
// which are then the ones that the use implies. This file finds the part of those
// generic arguments that the source text could state: a generic argument for each
// *declared parameter* of the declaration, which is a generic parameter that its
// generic parameters clause declares. The generic argument of a type parameter is a
// type, and that of a value parameter is a compile-time value. The file serves two
// uses:
//
// - A call can name a generic function without stating all of its generic arguments, as
//   `identity(1)` does for `func identity<T>(value: T) -> T`. The call then calls the
//   function at the generic arguments that its callee term states, and at those that
//   its arguments and the type that is expected of it imply for the other declared
//   parameters, which `inferGenericArguments` finds.
// - A generic extension applies to a type at the generic arguments that the type
//   implies, as `extension<T> Box<T> : I {}` applies to `Box<Int>` at `Int`.
//   `matchTypeWithExtendedTypeOfGenericExtension` finds them.
//
// ## The Match of a Type With a Declared Type
//
// A *declared type* of a generic declaration is a type that the declaration states, in
// which the declared parameters of the declaration stand for generic arguments that are
// not known yet: the type that a function states for a parameter, or the extended type
// of an extension. Both uses *match* a type, the *matched type*, with a declared type.
// The match walks the two types together, and gives each declared parameter what stands
// in its place in the matched type. That is a type for a type parameter. For a value
// parameter, it is the compile-time value that the matched type states there: the
// matched type `Fixed<3>` and the declared type `Fixed<N>` make the value parameter `N`
// the value `3`. The match fails when the two types differ anywhere else, or when a
// declared parameter would get two generic arguments that differ. The value table holds
// one value for each type, so the match is a comparison of values.
//
// The declared parameters of the declaration stand in a declared type as themselves.
// The matched type can mention the same declared parameters, as the type of an argument
// does in a generic function that calls itself, and they are types and compile-time
// values like any other there: the match looks for the declared parameters of the
// declaration in the declared type only.
//
// A declared type can also mention a generic parameter of a declaration around the
// generic declaration, as a function of `struct Box<T>` can mention `T`. The reference
// to the generic declaration states the argument of such a parameter, as
// `Box<Int>.make` states `Int`, and the match reads the parameter as that argument.
//
// A generic declaration with a constraint also has a witness parameter for the
// constraint, which stands in a declared type wherever a type takes the witness. The
// match gives a witness parameter no argument: the code that uses the match finds the
// witnesses once each declared parameter has a generic argument.
//
// A declared type can name an associated type through such a witness parameter, as
// `T.Element` does for `func first<T : IBox>(box: T, fallback: T.Element)`. Which type
// the associated type is depends on the witness, so a declared type that names it says
// nothing about a declared parameter, and the match lets the associated type agree with
// any type. The code that uses the match tests the matched type against the declared
// type at the witnesses that it finds.
//
// A declared type can state a stuck call as the generic argument of a value parameter,
// as `Fixed<N + 1>` does. The match does not invert an operation: it does not find the
// `N` for which `N + 1` is the value that the matched type states. Such a generic
// argument therefore says nothing about a declared parameter either, and the match lets
// the stuck call agree with any compile-time value. The code that uses the match tests
// the matched type against the declared type at the generic arguments that the match
// gives, at which the value table computes the call again.
//
// ## The Arguments of a Call
//
// `inferGenericArguments` takes the reference to a generic function, the generic
// arguments that the callee term of a call states for the first declared parameters of
// the function, and the arguments of the call, and gives a generic argument for each
// declared parameter of the function. A declared parameter with a stated argument has
// that argument, and the match treats it as a declared parameter to which an earlier
// argument of the call has given a generic argument. The code that resolves the call
// builds the reference to the function at those generic arguments, and treats that
// reference as it treats a function whose generic arguments the source text states: a
// function whose constraint does not hold for those generic arguments is not
// applicable, and neither is one with a parameter whose type, at the witnesses of the
// constraints, is not that of its argument.
//
// A parameter takes an argument that has the type of the parameter, and an argument
// that converts to that type implicitly, which a parameter group alone does: it
// converts to what its element converts to. The inference reads the *parts* of each
// argument, which `PartOfArgument` defines: the elements of a tuple whose parameter has
// a tuple type with as many elements, and any other argument as a whole. Each part has
// a declared type that takes it. How the inference reads a part depends on whether the
// part has a type of its own:
//
// - The inference matches the type of a part that has a type of its own with the
//   declared type that takes the part. For a part that is a parameter group, it matches
//   that type or the type of an element inside the part, as
//   `matchTypeOfArgumentWithDeclaredType` describes.
// - A literal, a pending call and a tuple that is a part wait for the type that is
//   expected of them. Such a part gives a declared parameter a type only when the
//   declared type that takes the part is that declared parameter alone, and no part
//   with a type of its own has given the declared parameter a type. The declared
//   parameter then gets a default type of one of its parts that wait: the first, in the
//   order of the arguments of the call, that each of those parts can have. The
//   arguments `1` and `2.5` for one declared parameter therefore make it `Float`. Of
//   the declared parameters, only a type parameter can be the whole declared type that
//   takes a part, so a value parameter gets its generic argument from a match alone.
//
// When the caller knows the type that is expected of the call, we use it after the
// matches of the parts that have a type and before the default types of the parts that
// wait. We suppose that the result type of the function is that type, and match the
// expected type with the declared result type, which gives a generic argument to each
// declared parameter that the result type mentions and that no part with a type of its
// own has given one. The call `f(1)` of `func f<T>(a: T) -> T`, of which a `Float` is
// expected, therefore calls the function at `Float`, and the defaults of the literal
// decide nothing. The expected type decides no more than that: the code that resolves
// the call tests whether the result of the call stands where the type is expected.
//
// ## The Extended Type of an Extension
//
// `matchTypeWithExtendedTypeOfGenericExtension` matches a type with the extended type
// of a generic extension, which is the one declared type of the extension. The code
// that looks for the extensions that apply to a type finds the witnesses of the
// constraints of the extension at the generic arguments that the match gives, and then
// requires that the extended type, at those generic arguments and witnesses, is the
// type.
//

namespace SlangRemastered
{

namespace
{

/// The state of the inference of the generic arguments of one generic declaration: a
/// generic function, whose generic arguments the arguments of a call imply, or a
/// generic extension, whose generic arguments a type that it extends implies.
///
/// In the comments on the functions of the inference, *the generic declaration* is that
/// declaration, and an *enclosing declaration* is a declaration that it stands in, at
/// any depth.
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
    /// that declaration itself.
    ///
    const Value* referenceToDeclaration = nullptr;

    /// The declared parameters of the generic declaration.
    ///
    ConstArrayView<const DeclBinding*> declaredParameters;

    /// The generic argument that each declared parameter has so far, or null for a
    /// declared parameter without one: the argument that the callee term states for the
    /// parameter, or the one that the inference has given it. The list holds one entry
    /// for each declared parameter, in the order of `declaredParameters`.
    ///
    List<const Value*> declaredArguments;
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

/// Is `partOfDeclaredType` a witness parameter of the generic declaration of
/// `inference` alone?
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
/// of the generic declaration of `inference`, or the parts of those two types that
/// stand in the same place. For a function, they are the type of an argument and the
/// declared type of its parameter, and for an extension, a type and the extended type.
/// Neither may have an error.
///
/// Returns whether the two agree. When they agree, each declared parameter of the
/// generic declaration that `partOfDeclaredType` mentions has, as its generic argument,
/// what stands in its place in `partOfType`. When they do not, the match has given a
/// generic argument to some of those declared parameters, to all of them or to none.
///
bool matchPartOfTypeWithPartOfDeclaredType(
    Inference& inference,
    const Value* partOfType,
    const Value* partOfDeclaredType)
{
    // A declared parameter of the generic declaration gets what stands in its place as
    // its generic argument, and agrees with whatever stands in its place later when
    // that is the same value. What stands in the place of a type parameter is a type.
    // What stands in the place of a value parameter is a compile-time value of its
    // type: a value parameter is no type, so a declared type without an error holds one
    // only as the generic argument of a value parameter of some generic declaration,
    // and we reach that generic argument only once we have found that the type holds a
    // reference to the same declaration there.
    //
    const Index indexOfDeclaredParameter =
        findIndexOfDeclaredParameter(inference, partOfDeclaredType);
    if (indexOfDeclaredParameter >= 0)
    {
        const Value*& declaredArgument = inference.declaredArguments[indexOfDeclaredParameter];
        if (!declaredArgument)
            declaredArgument = partOfType;
        return declaredArgument == partOfType;
    }

    // A witness parameter of the generic declaration stands in a declared type where a
    // type takes a witness, as `Box<T>` does for a struct `Box` that states a
    // constraint. What stands in its place in the type is the witness that this type
    // states. We let the two agree, because the match gives the generic declaration no
    // witness: the code that uses the match finds the witnesses for the generic
    // arguments that the match gives, and then tests the type against the declared type
    // at those witnesses.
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
    // takes a witness. When the witness parameter at the root of its witness belongs to
    // the generic declaration, the requirement is whatever satisfies it for the witness
    // that the code which uses the match finds, so we let the requirement agree with
    // anything, as we do for the witness parameter itself. Any other witness parameter
    // belongs to an enclosing declaration. The reference to the generic declaration
    // states the generic arguments of each enclosing declaration, which settle what
    // satisfies the requirement, so we compare what the part of the declared type is at
    // the generic arguments of that reference.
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
        if (doesValueHaveError(partAtArgumentsOfReference))
            return true;
        return partAtArgumentsOfReference == partOfType;
    }

    // A stuck call computes a compile-time value from the values of its arguments, as
    // `N + 1` does in the declared type `Fixed<N + 1>`. We do not invert the operation
    // of the call to find the arguments for which it gives what stands in its place, so
    // the call says nothing about a declared parameter, and we let it agree with
    // anything. The code that uses the match tests the type against the declared type
    // at the generic arguments that the match gives.
    //
    if (partOfDeclaredType->valueClass == ValueClass::CallValue)
        return true;

    // Any other part of a declared type without operands mentions no generic
    // parameter of the generic declaration. It can be a generic parameter of an
    // enclosing declaration, whose argument the reference to the generic declaration
    // states, so we compare what the part is at the generic arguments of that
    // reference.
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

/// Is `declaredType` a declared parameter of the generic declaration of `inference`
/// alone, which has no generic argument so far?
///
bool isDeclaredParameterWithoutArgument(const Inference& inference, const Value* declaredType)
{
    // A declared type that is anything but one of those declared parameters alone is no
    // such parameter.
    //
    const Index indexOfDeclaredParameter = findIndexOfDeclaredParameter(inference, declaredType);
    if (indexOfDeclaredParameter < 0)
        return false;
    return inference.declaredArguments[indexOfDeclaredParameter] == nullptr;
}

/// Match the type of an argument with `declaredType`, the declared type of the
/// parameter that takes the argument. `typesOfArgument` holds the type of the argument
/// and then, for an argument that is a parameter group, the type of its element, the
/// type of the element of that element when it is a parameter group in turn, and so on.
/// Its last type is therefore no parameter group type. Neither `declaredType` nor a
/// type of the list may have an error.
///
/// A parameter group stands where its element does, so a parameter takes an argument
/// that is a parameter group, or an element inside it. The match decides which:
///
/// - A declared type that is a declared parameter alone, without a generic argument so
///   far, matches every type. It takes the last type of `typesOfArgument`, so that a
///   generic function works on the value that a parameter group holds, as an operator
///   does.
/// - Any other declared type takes the first type of `typesOfArgument` that it matches.
///
/// Returns whether `declaredType` matches the type that it takes. When it does, the
/// declared parameters have the generic arguments of that match, as
/// `matchPartOfTypeWithPartOfDeclaredType` gives them. When it matches none of the
/// types, the declared parameters have the generic arguments that they had before.
///
bool matchTypeOfArgumentWithDeclaredType(
    Inference& inference,
    const List<const Value*>& typesOfArgument,
    const Value* declaredType)
{
    if (isDeclaredParameterWithoutArgument(inference, declaredType))
    {
        return matchPartOfTypeWithPartOfDeclaredType(
            inference,
            typesOfArgument.getLast(),
            declaredType);
    }

    // A match that fails can have given a declared parameter a generic argument, so
    // each match starts from the generic arguments as they were before the first.
    //
    const List<const Value*> declaredArgumentsBefore = inference.declaredArguments;
    for (const Value* typeOfArgument : typesOfArgument)
    {
        if (matchPartOfTypeWithPartOfDeclaredType(inference, typeOfArgument, declaredType))
            return true;
        inference.declaredArguments = declaredArgumentsBefore;
    }
    return false;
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
        if (inference.declaredArguments[i])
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

bool Checker::canWaitingPartsHaveTypesFromMatch(
    const CheckContext& context,
    const List<PartOfArgument>& parts,
    const List<List<Index>>& waitingPartsOfDeclaredParameters,
    const List<const Value*>& genericArgumentsBeforeMatch,
    const List<const Value*>& genericArgumentsAfterMatch)
{
    for (Index i = 0; i < genericArgumentsAfterMatch.getCount(); i++)
    {
        // The match gives a generic argument only to a declared parameter that had
        // none, and it need not give one to each of those.
        //
        if (genericArgumentsBeforeMatch[i])
            continue;
        if (!genericArgumentsAfterMatch[i])
            continue;
        const bool canPartsHaveType = canEachPartHaveType(
            context,
            parts,
            waitingPartsOfDeclaredParameters[i],
            genericArgumentsAfterMatch[i]);
        if (!canPartsHaveType)
            return false;
    }
    return true;
}

OutcomeOfInference Checker::inferGenericArguments(
    const CheckContext& context,
    const Value* candidate,
    ConstArrayView<const Value*> statedArguments,
    const List<PreparedTerm>& arguments,
    const Value* expectedResultType,
    List<const Value*>& outDeclaredArguments,
    bool& outHasArgumentFromDefaultTypes)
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

    // A declared parameter whose generic argument the callee term states has that
    // argument from the start. The match then requires what stands in the place of the
    // parameter, in the type of an argument of the call, to be that argument, as it
    // does for a declared parameter to which an earlier argument of the call has given
    // a generic argument.
    //
    const Index statedArgumentCount = statedArguments.getCount();
    SLANG_ASSERT(statedArgumentCount <= declaredParameterCount);
    for (Index i = 0; i < statedArgumentCount; i++)
        inference.declaredArguments.add(statedArguments[i]);
    for (Index i = statedArgumentCount; i < declaredParameterCount; i++)
        inference.declaredArguments.add(nullptr);

    // First, we take each argument apart into its parts, each with the declared type
    // that takes it, because the rules of the inference apply to one part at a time.
    //
    bool hasMetError = false;
    List<PartOfArgument> parts;
    for (Index i = 0; i < argumentCount; i++)
    {
        const PreparedTerm& argument = arguments[i];
        const ParamOfCallee param = getParamOfCallee(function, params, i);

        // An argument with an error rules no function out, and neither does a
        // parameter whose type has an error. Each has been reported, and neither says
        // what a declared parameter is.
        //
        if (doesTermHaveError(argument))
        {
            hasMetError = true;
            continue;
        }
        if (doesValueHaveError(param.type))
        {
            hasMetError = true;
            continue;
        }
        appendPartsOfArgument(argument, param.type, param.passingMode, param.name, parts);
    }

    // Then, we match each part that has a type of its own with the declared type that
    // takes it. For each declared parameter, we also note the parts that wait for a
    // type and could give the declared parameter one, in the order of the arguments of
    // the call. Only a type parameter can have such a part, because a value parameter
    // is no type, so it is the declared type that takes no part.
    //
    List<List<Index>> waitingPartsOfDeclaredParameters;
    for (Index i = 0; i < declaredParameterCount; i++)
        waitingPartsOfDeclaredParameters.add(List<Index>());
    for (Index i = 0; i < parts.getCount(); i++)
    {
        const PartOfArgument& part = parts[i];
        switch (part.term->kind)
        {
        case PreparedTerm::Kind::Checked:
            // A term that is no proper value has no proper type as its classifier, so
            // no parameter takes the term, and the classifier gives no declared
            // parameter a type.
            //
            if (!isProperValue(part.term->expr))
                return OutcomeOfInference::NotApplicable;

            // A parameter group stands where its element does, so the declared type
            // takes the type of the part or, for a part that is a parameter group, the
            // type of an element inside it.
            //
            if (!matchTypeOfArgumentWithDeclaredType(
                    inference,
                    getTypeAndTypesInsideParameterGroupTypes(part.term->expr->classifier),
                    part.declaredType))
            {
                return OutcomeOfInference::NotApplicable;
            }
            break;

        // A part that waits for a type has no type to match, so it says nothing about a
        // declared parameter that lies inside the declared type that takes it, as `T`
        // lies inside `Box<T>`. It can give a type only to a declared type that is a
        // declared parameter alone, which then is whatever type the part has. A tuple
        // is a part only when the declared type that takes it is no tuple type with as
        // many elements. Like a literal, it has no type until one is expected of it, or
        // until it takes its default type.
        //
        case PreparedTerm::Kind::Literal:
        case PreparedTerm::Kind::PendingCall:
        case PreparedTerm::Kind::Tuple:
            {
                if (!doesPassingModeTakePlace(part.passingMode))
                {
                    const Index indexOfDeclaredParameter =
                        findIndexOfDeclaredParameter(inference, part.declaredType);
                    if (indexOfDeclaredParameter >= 0)
                        waitingPartsOfDeclaredParameters[indexOfDeclaredParameter].add(i);
                    break;
                }

                // A parameter that takes a place takes none of these terms, because
                // none of them is a place, so no type that is expected of the part
                // could make the parameter take it. The part then does not wait: it has
                // its default type, as a term with a type of its own has its type. The
                // function then gets its generic arguments, and the check of the call
                // reports that the argument is no place. A part without a default type
                // says nothing.
                //
                const Value* defaultType = findDefaultType(context, *part.term);
                if (!defaultType)
                    break;
                if (doesValueHaveError(defaultType))
                {
                    hasMetError = true;
                    break;
                }
                if (!matchPartOfTypeWithPartOfDeclaredType(
                        inference,
                        defaultType,
                        part.declaredType))
                {
                    return OutcomeOfInference::NotApplicable;
                }
                break;
            }

        // The checker cannot pass a function as a value yet, so no parameter takes a
        // name of functions.
        //
        default:
            return OutcomeOfInference::NotApplicable;
        }
    }

    // Then, the type that is expected of the call says what the result type of the
    // function is, which can give a generic argument to a declared parameter that the
    // arguments of the call leave without one: the result type `T` of `f<T>(a: T)` is
    // the type that is expected of the call `f(1)`.
    //
    // The match gives its generic arguments together or not at all. It gives none when
    // the result type cannot be the expected type, and when an argument that waits for
    // a type cannot have the type that the match gives its parameter, as the literal
    // `1.5` cannot be an `Int`. The expected type then decides nothing about the call,
    // and the subsumption rule says, once the call is built, whether its result stands
    // where that type is expected.
    //
    if (expectedResultType)
    {
        const List<const Value*> genericArgumentsBeforeMatch = inference.declaredArguments;
        const bool canResultTypeBeExpectedType = matchPartOfTypeWithPartOfDeclaredType(
            inference,
            expectedResultType,
            getResultTypeOfFuncType(funcType));
        if (!canResultTypeBeExpectedType)
        {
            // A match that fails can have given some generic arguments before it
            // failed, and we drop them.
            //
            inference.declaredArguments = genericArgumentsBeforeMatch;
        }
        else if (!canWaitingPartsHaveTypesFromMatch(
                     context,
                     parts,
                     waitingPartsOfDeclaredParameters,
                     genericArgumentsBeforeMatch,
                     inference.declaredArguments))
        {
            // A part that waits cannot have the type that the match gives its declared
            // parameter, so the match gives nothing.
            //
            inference.declaredArguments = genericArgumentsBeforeMatch;
        }
    }

    // Last, each declared parameter that is still without a generic argument gets a
    // type from the parts that wait for it, when they agree on one.
    //
    bool hasArgumentFromDefaultTypes = false;
    for (Index i = 0; i < declaredParameterCount; i++)
    {
        if (inference.declaredArguments[i])
            continue;
        inference.declaredArguments[i] = findDefaultTypeThatPartsShare(
            context,
            parts,
            waitingPartsOfDeclaredParameters[i],
            hasMetError);
        if (inference.declaredArguments[i])
            hasArgumentFromDefaultTypes = true;
    }

    const OutcomeOfInference outcome = getOutcomeOfInference(inference, hasMetError);
    if (outcome != OutcomeOfInference::Inferred)
        return outcome;
    outDeclaredArguments.addRange(inference.declaredArguments);
    outHasArgumentFromDefaultTypes = hasArgumentFromDefaultTypes;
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
        inference.declaredArguments.add(nullptr);
    if (!matchPartOfTypeWithPartOfDeclaredType(inference, type, extendedType))
        return false;
    outDeclaredArguments.addRange(inference.declaredArguments);
    return true;
}

/// Append `argument` to `outParts` as one part, with the declared type `declaredType`,
/// the passing mode `passingMode` and the name `nameOfParam` of its parameter.
///
static void appendArgumentAsOnePart(
    const PreparedTerm& argument,
    const Value* declaredType,
    PassingMode passingMode,
    UnownedStringSlice nameOfParam,
    List<PartOfArgument>& outParts)
{
    PartOfArgument part;
    part.term = &argument;
    part.declaredType = declaredType;
    part.passingMode = passingMode;
    part.nameOfParam = nameOfParam;
    outParts.add(part);
}

/// Append to `outParts` the parts of `argument`, an argument of a call, whose parameter
/// has the declared type `declaredType`, the passing mode `passingMode` and the name
/// `nameOfParam`. Neither `argument` nor `declaredType` has an error.
///
void Checker::appendPartsOfArgument(
    const PreparedTerm& argument,
    const Value* declaredType,
    PassingMode passingMode,
    UnownedStringSlice nameOfParam,
    List<PartOfArgument>& outParts)
{
    // Any argument but a tuple is one part.
    //
    if (argument.kind != PreparedTerm::Kind::Tuple)
    {
        appendArgumentAsOnePart(argument, declaredType, passingMode, nameOfParam, outParts);
        return;
    }

    // A tuple whose parameter has a tuple type with as many elements has the parts of
    // its elements as its parts: each element is passed as a value of the element type
    // at its position.
    //
    if (const ValueRef<TupleType> tupleType =
            findTupleTypeThatGivesTupleItsElementTypes(declaredType, argument))
    {
        const ConstArrayView<const Value*> elementTypes = getElementsOfTupleType(tupleType);
        for (Index i = 0; i < elementTypes.getCount(); i++)
        {
            appendPartsOfArgument(
                argument.elements[i],
                elementTypes[i],
                PassingMode::In,
                nameOfParam,
                outParts);
        }
        return;
    }

    // A tuple whose parameter has any other declared type is one part as well.
    //
    appendArgumentAsOnePart(argument, declaredType, passingMode, nameOfParam, outParts);
}

/// Get the first default type, among those of the parts at `indicesOfParts`, that each
/// of those parts can have. `parts` are parts of the arguments of a call, and
/// `indicesOfParts` are indices into `parts`, in their order, of parts that wait for a
/// type.
///
/// Returns null when the parts share no such type, and when there are none. The
/// function sets `outHasMetError` when it meets a default type that has an error,
/// which it skips, and leaves `outHasMetError` as it is otherwise.
///
const Value* Checker::findDefaultTypeThatPartsShare(
    const CheckContext& context,
    const List<PartOfArgument>& parts,
    const List<Index>& indicesOfParts,
    bool& outHasMetError)
{
    for (const Index indexOfPart : indicesOfParts)
    {
        // A pending call that its defaults do not decide has no default type, and
        // neither has a tuple with an element without one. The default type of a
        // pending call can have an error, which the declaration of its callee has
        // reported.
        //
        const Value* defaultType = findDefaultType(context, *parts[indexOfPart].term);
        if (!defaultType)
            continue;
        if (doesValueHaveError(defaultType))
        {
            outHasMetError = true;
            continue;
        }
        if (canEachPartHaveType(context, parts, indicesOfParts, defaultType))
            return defaultType;
    }
    return nullptr;
}

/// Can each of the parts at `indicesOfParts` be passed when the declared type that
/// takes it is `type`? `parts` and `indicesOfParts` are as
/// `findDefaultTypeThatPartsShare` takes them.
///
bool Checker::canEachPartHaveType(
    const CheckContext& context,
    const List<PartOfArgument>& parts,
    const List<Index>& indicesOfParts,
    const Value* type)
{
    for (const Index indexOfPart : indicesOfParts)
    {
        // The part is passed to its parameter as the parameter would take it if the
        // declared type that takes the part were `type`.
        //
        const PartOfArgument& part = parts[indexOfPart];
        ParamOfCallee param;
        param.type = type;
        param.passingMode = part.passingMode;
        param.name = part.nameOfParam;
        if (!canPass(context, *part.term, param))
            return false;
    }
    return true;
}

} // namespace SlangRemastered
