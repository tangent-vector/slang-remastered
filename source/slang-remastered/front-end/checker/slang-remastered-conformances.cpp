// slang-remastered-conformances.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"

//
// # Checking Conformances
//
// A struct states each interface that it conforms to as a base of its bases clause,
// and collection gives each base a declaration of its own: a *conformance*. This file
// implements the two analyses about a conformance:
//
// - `ConformanceTarget` computes the proposition that the conformance states: that the
//   type of the struct conforms to the interface that the base names.
// - `Satisfaction` computes, for one *requirement* of that interface, which is one
//   member of the interface, the member of the struct that satisfies it.
//
// An interface is a contract with one parameter, which the source text does not
// write: its *conforming type*. A function of the interface that is called on an
// instance takes an instance of the conforming type, and the proposition of a
// conformance gives the conforming type its argument: the type of the struct.
//
// A requirement is stated in terms of the parameters of the interface, which are the
// conforming type and the generic parameters of a generic interface. What a struct
// must provide for a requirement is the requirement at the arguments that the
// proposition gives those parameters. For `interface IBox<T> { func get() -> T; }`
// and `struct IntBox : IBox<Int>`, the requirement `get` has the function type
// `(IntBox) -> Int` for the struct, and a function `get` of the struct with that type
// satisfies it.
//
// Types are equal only when they are the same value, because the checker has no
// conversion yet, so a member satisfies a function requirement only when it has
// exactly the function type that the requirement has for the struct.
//
// The file also holds what the checker does with witnesses. The constraint that a
// generic type parameter states after its name is a witness parameter, whose
// proposition `getPropositionOfWitnessParam` computes. A reference to a generic
// declaration with such a constraint states a witness for it, which
// `specializeGenericAtTypes` finds with `findWitness`: a conformance of a struct, or
// the witness parameter of a generic type parameter.
//

namespace SlangRemastered
{

bool isReferenceToInterface(const Value* value)
{
    if (!isValueOfClass(value, ValueClass::Path))
        return false;
    return getContentOfPath(value)->contentClass == DeclContentClass::Interface;
}

namespace
{

/// Can the checker judge what satisfies the requirement of `requirement`? It judges a
/// function without generic parameters, and no other kind of requirement yet.
///
bool canCheckerJudgeRequirement(const DeclBinding* requirement)
{
    // The binding of a generic function holds a generic content, so the class `Func`
    // on the content of a binding says that the function has no generic parameters.
    //
    return requirement->content->contentClass == DeclContentClass::Func;
}

/// Is the requirement of `requirement` the first requirement of its interface that the
/// checker cannot judge?
///
bool isFirstRequirementThatCheckerCannotJudge(const DeclBinding* requirement)
{
    const DeclContent* interfaceContent = requirement->scope->owner;
    for (const DeclBinding* other : getRequirementsOfInterface(interfaceContent))
    {
        if (!canCheckerJudgeRequirement(other))
            return other == requirement;
    }
    return false;
}

/// Does the function of `requirement` have a body, which a type that conforms to the
/// interface uses when it has no function of its own for the requirement?
///
/// `requirement` must be the binding of a function.
///
bool doesFunctionRequirementHaveBody(const DeclBinding* requirement)
{
    auto function = as<CSTFunctionDeclaration>(requirement->syntaxNode);
    SLANG_ASSERT(function);
    return function->body != nullptr;
}

} // namespace

AnalysisResult Checker::computeConformanceTarget(AnalysisRun& run)
{
    SLANG_ASSERT(run.key.analysis == Analysis::ConformanceTarget);
    const DeclBinding* binding = run.key.binding;

    // Collection creates a conformance for a base of a struct alone, in the member
    // scope of the struct. The bases clause stands before the body of the struct, so
    // its names are looked up from the scope around the members, which holds the
    // generic parameters of the struct when it has any.
    //
    const DeclContent* owner = binding->scope->owner;
    SLANG_ASSERT(owner->contentClass == DeclContentClass::Struct);
    CheckContext context;
    context.run = &run;
    context.scope = binding->scope->parent;
    context.tree = binding->tree;

    // The error value stands for the proposition of a conformance that we report, and
    // of one whose base or whose struct a diagnostic has already reported.
    //
    AnalysisResult result;
    result.value = m_values.getErrorValue();
    const CSTTerm* baseTerm = static_cast<const CSTTerm*>(binding->syntaxNode);
    const Value* base = evaluateStaticTerm(context, baseTerm);
    if (isValueOfClass(base, ValueClass::ErrorValue))
        return result;
    const Value* conformingType = getSelfReference(context, owner->binding);
    if (doesTypeHaveError(conformingType))
        return result;

    // A struct has no base but an interface: the language has no inheritance of
    // structs. A generic interface is an interface only at its generic arguments.
    //
    if (!isReferenceToInterface(base))
    {
        StringBuilder textOfBase;
        appendValue(textOfBase, base);
        diagnose(
            context,
            Diagnostics::BaseOfStructMustBeInterface{
                .decl = owner->binding->name,
                .baseType = textOfBase.produceString(),
                .inheritanceDecl = getRangeOfNode(*context.tree, baseTerm)});
        return result;
    }

    result.value = m_values.getConformanceProposition(base, conformingType);
    return result;
}

const Value* Checker::getPropositionOfWitnessParam(
    const CheckContext& context,
    const DeclBinding* binding)
{
    // The parser has reported a constraint that lacks its term.
    //
    auto clause = as<CSTTypeAscriptionClause>(binding->syntaxNode);
    SLANG_ASSERT(clause);
    const CSTTerm* term = getTypeTermOrNull(clause);
    if (!term)
        return m_values.getErrorValue();

    const Value* constraint = evaluateStaticTerm(context, term);
    if (isValueOfClass(constraint, ValueClass::ErrorValue))
        return m_values.getErrorValue();

    // A constraint names an interface, as a base of a struct does. A generic
    // interface is an interface only at its generic arguments.
    //
    if (!isReferenceToInterface(constraint))
    {
        StringBuilder textOfConstraint;
        appendValue(textOfConstraint, constraint);
        diagnose(
            context,
            Diagnostics::InvalidTypeForConstraint{
                .type = textOfConstraint.produceString(),
                .typeExp = getRangeOfNode(*context.tree, term)});
        return m_values.getErrorValue();
    }

    const Value* constrainedType =
        getReferenceFromInside(context, getTypeParamOfWitnessParam(binding));
    return m_values.getConformanceProposition(constraint, constrainedType);
}

const Value* Checker::findWitnessOfConstrainedType(const CheckContext& context, const Value* type)
{
    if (type->valueClass != ValueClass::DirectDeclRef)
        return nullptr;
    const DeclBinding* typeParam = getBindingOfPath(type);
    if (typeParam->content->contentClass != DeclContentClass::GenericTypeParam)
        return nullptr;
    const DeclBinding* witnessParam = findWitnessParamOfTypeParam(typeParam);
    if (!witnessParam)
        return nullptr;
    return getReferenceFromInside(context, witnessParam);
}

const Scope* Checker::getScopeOfRequirementsOfWitness(
    const CheckContext& context,
    const Value* witness)
{
    const Value* proposition = getPropositionOfWitness(context, witness);
    if (!isValueOfClass(proposition, ValueClass::ConformanceProposition))
        return nullptr;
    return getContentOfPath(getInterfaceOfConformanceProposition(proposition))->memberScope;
}

const Value* Checker::getPropositionOfWitness(const CheckContext& context, const Value* witness)
{
    // The proposition that a witness proves is what the witness has in the place of
    // a type. The fact of `Signature` about a witness parameter states it, and so
    // does the fact of `ConformanceTarget` about a conformance, each in terms of the
    // generic parameters that its declaration can name.
    //
    const DeclBinding* binding = getBindingOfPath(witness);
    if (binding->content->contentClass == DeclContentClass::WitnessParam)
        return getTypeOfReference(context, witness);

    SLANG_ASSERT(binding->content->contentClass == DeclContentClass::Conformance);
    const Value* proposition = requireFact(context.run, Analysis::ConformanceTarget, binding).value;
    return m_values.substituteArgumentsOfPath(proposition, witness);
}

const Value* Checker::findWitness(const CheckContext& context, const Value* proposition)
{
    SLANG_ASSERT(isValueOfClass(proposition, ValueClass::ConformanceProposition));
    const Value* conformingType = getConformingTypeOfConformanceProposition(proposition);

    // A generic type parameter conforms to the interface of the constraint that it
    // states, and to no other interface. A constraint with an error could name the
    // interface of the proposition, and a diagnostic has reported it.
    //
    if (const Value* witness = findWitnessOfConstrainedType(context, conformingType))
    {
        const Value* propositionOfWitness = getPropositionOfWitness(context, witness);
        if (propositionOfWitness == proposition)
            return witness;
        if (isValueOfClass(propositionOfWitness, ValueClass::ErrorValue))
            return m_values.getErrorValue();
        return nullptr;
    }

    // A struct conforms to the interface of each of its conformances. Two
    // propositions are the same value when they state the same thing, because the
    // table of values holds one value for each structure.
    //
    if (!isValueOfClass(conformingType, ValueClass::Path))
        return nullptr;
    const DeclContent* contentOfType = getContentOfPath(conformingType);
    if (contentOfType->contentClass != DeclContentClass::Struct)
        return nullptr;
    bool hasConformanceWithError = false;
    for (const DeclBinding* member : contentOfType->memberScope->bindings)
    {
        if (member->content->contentClass != DeclContentClass::Conformance)
            continue;
        const Value* witness = m_values.getStaticMemberRef(conformingType, member);
        const Value* propositionOfWitness = getPropositionOfWitness(context, witness);
        if (propositionOfWitness == proposition)
            return witness;
        if (isValueOfClass(propositionOfWitness, ValueClass::ErrorValue))
            hasConformanceWithError = true;
    }

    // A base with an error could name the interface of the proposition, and a
    // diagnostic has reported it.
    //
    if (hasConformanceWithError)
        return m_values.getErrorValue();
    return nullptr;
}

OutcomeOfSpecialization Checker::specializeGenericAtTypes(
    const CheckContext& context,
    const Value* generic,
    ConstArrayView<const Value*> typeArguments,
    const Value*& outSpecialized,
    UnmetConstraint& outUnmetConstraint)
{
    // The parameter scope of a generic declaration holds the generic parameters that
    // its clause declares, and after them a witness parameter for each constraint.
    // A reference to what the declaration wraps states an argument for each.
    //
    const DeclContent* genericContent = getContentOfPath(generic);
    SLANG_ASSERT(genericContent->contentClass == DeclContentClass::Generic);
    const ConstArrayView<const DeclBinding*> parameters = genericContent->parameterScope->bindings;
    const Index declaredParameterCount = getDeclaredParamsOfGeneric(genericContent).getCount();
    SLANG_ASSERT(typeArguments.getCount() == declaredParameterCount);

    // A constraint is stated in terms of the generic parameters that the declaration
    // can name, and its witness proves the constraint at the arguments of the
    // reference. The reference with each witness parameter as its own argument gives
    // every other parameter its argument, so the constraint at the arguments of that
    // reference is the proposition that needs a witness.
    //
    List<const Value*> arguments;
    for (const Value* typeArgument : typeArguments)
        arguments.add(typeArgument);
    for (Index i = declaredParameterCount; i < parameters.getCount(); i++)
        arguments.add(m_values.getDirectDeclRef(parameters[i]));
    const Value* referenceWithoutWitnesses = m_values.getSpecializedValue(
        generic,
        makeConstArrayView(arguments.getBuffer(), arguments.getCount()));

    for (Index i = declaredParameterCount; i < parameters.getCount(); i++)
    {
        const Value* constraint =
            requireFact(context.run, Analysis::Signature, parameters[i]).value;
        if (isValueOfClass(constraint, ValueClass::ErrorValue))
            return OutcomeOfSpecialization::BlockedByError;

        const Value* proposition =
            m_values.substituteArgumentsOfPath(constraint, referenceWithoutWitnesses);
        const Value* witness = findWitness(context, proposition);
        if (!witness)
        {
            outUnmetConstraint.witnessParam = parameters[i];
            outUnmetConstraint.proposition = proposition;
            return OutcomeOfSpecialization::LacksWitness;
        }
        if (isValueOfClass(witness, ValueClass::ErrorValue))
            return OutcomeOfSpecialization::BlockedByError;
        arguments[i] = witness;
    }

    outSpecialized = m_values.getSpecializedValue(
        generic,
        makeConstArrayView(arguments.getBuffer(), arguments.getCount()));
    return OutcomeOfSpecialization::Specialized;
}

void Checker::reportUnmetConstraint(
    const CheckContext& context,
    const UnmetConstraint& unmetConstraint,
    SourceRange range)
{
    const Value* proposition = unmetConstraint.proposition;
    StringBuilder textOfType;
    appendValue(textOfType, getConformingTypeOfConformanceProposition(proposition));
    StringBuilder textOfInterface;
    appendValue(textOfInterface, getInterfaceOfConformanceProposition(proposition));
    diagnose(
        context,
        Diagnostics::TypeArgumentForGenericParameterDoesNotConformToInterface{
            .typeArg = textOfType.produceString(),
            .param = getTypeParamOfWitnessParam(unmetConstraint.witnessParam)->name,
            .interface = textOfInterface.produceString(),
            .location = range});
}

AnalysisResult Checker::computeSatisfaction(AnalysisRun& run)
{
    SLANG_ASSERT(run.key.analysis == Analysis::Satisfaction);
    const DeclBinding* conformance = run.key.binding;
    const DeclBinding* requirement = run.key.requirement;

    // Collection puts a conformance in the member scope of its struct, which is the
    // scope of the members that can satisfy a requirement.
    //
    const Scope* membersOfStruct = conformance->scope;
    CheckContext context;
    context.run = &run;
    context.scope = membersOfStruct;
    context.tree = conformance->tree;
    const SourceRange rangeOfBase = getRangeOfNode(*context.tree, conformance->syntaxNode);

    // The error value stands for what satisfies a requirement that nothing satisfies,
    // or whose satisfaction we cannot judge.
    //
    AnalysisResult result;
    result.value = m_values.getErrorValue();

    // The key of a fact of `Satisfaction` names a requirement of the interface of a
    // proposition, so the conformance states one.
    //
    const Value* proposition = requireFact(&run, Analysis::ConformanceTarget, conformance).value;
    SLANG_ASSERT(isValueOfClass(proposition, ValueClass::ConformanceProposition));

    // An interface can have many requirements that we cannot judge, and each
    // conformance to it would then get as many reports that say the same. We report
    // the conformance once, for the first of those requirements.
    //
    if (!canCheckerJudgeRequirement(requirement))
    {
        if (isFirstRequirementThatCheckerCannotJudge(requirement))
        {
            diagnoseNotSupportedYet(
                context,
                "a conformance to an interface with a requirement other than a function "
                "without generic parameters",
                rangeOfBase);
        }
        return result;
    }

    // The parser has reported a function that lacks its name, and no member of the
    // struct has the name of such a requirement.
    //
    if (requirement->name.getLength() == 0)
        return result;

    // The function type of the requirement is stated in terms of the parameters of
    // the interface, and the member that satisfies the requirement has that type at
    // the arguments of the proposition. A diagnostic has reported a requirement, or
    // an argument of the proposition, whose type has an error.
    //
    const Value* typeOfRequirement = requireFact(&run, Analysis::Signature, requirement).value;
    const Value* requiredType =
        m_values.substituteArgumentsOfProposition(typeOfRequirement, proposition);
    if (doesTypeHaveError(requiredType))
        return result;

    // A member satisfies the requirement when it is a function without generic
    // parameters that has the name of the requirement, that is called in the same
    // way, on an instance or on none, and that has the required type.
    //
    const InstanceSource instanceSource = getInstanceSourceOfCallable(requirement);
    const ConstArrayView<const DeclBinding*> membersWithName =
        findBindingsWithName(*membersOfStruct, requirement->name);
    bool hasGenericFunctionWithName = false;
    bool hasFunctionWithErrorInType = false;
    for (const DeclBinding* member : membersWithName)
    {
        if (getLeafContent(member)->contentClass != DeclContentClass::Func)
            continue;
        if (member->content->contentClass == DeclContentClass::Generic)
        {
            hasGenericFunctionWithName = true;
            continue;
        }
        if (getInstanceSourceOfCallable(member) != instanceSource)
            continue;
        const Value* typeOfMember = requireFact(&run, Analysis::Signature, member).value;
        if (doesTypeHaveError(typeOfMember))
        {
            hasFunctionWithErrorInType = true;
            continue;
        }
        if (typeOfMember != requiredType)
            continue;
        result.value = getReferenceFromInside(context, member);
        return result;
    }

    // No member satisfies the requirement. A function whose type has an error could
    // be the one that the struct means for the requirement, and a diagnostic has
    // reported its type, so we report nothing more.
    //
    if (hasFunctionWithErrorInType)
        return result;

    // A generic function could satisfy the requirement at generic arguments that the
    // required type implies, which we do not infer here yet.
    //
    if (hasGenericFunctionWithName)
    {
        diagnoseNotSupportedYet(
            context,
            "a generic function as the member that satisfies a requirement of an interface",
            rangeOfBase);
        return result;
    }

    // A requirement with a body is satisfied by that body, which we do not check yet.
    //
    if (doesFunctionRequirementHaveBody(requirement))
    {
        diagnoseNotSupportedYet(
            context,
            "a conformance that uses the body of a function of an interface",
            rangeOfBase);
        return result;
    }

    // The struct has either no member with the name of the requirement, or members
    // with the name that are not what the requirement asks for. We report the first
    // of those members, which stands for all of them.
    //
    if (membersWithName.getCount() == 0)
    {
        StringBuilder textOfType;
        appendValue(textOfType, getConformingTypeOfConformanceProposition(proposition));
        diagnose(
            context,
            Diagnostics::TypeDoesntImplementInterfaceRequirement{
                .type = textOfType.produceString(),
                .member = requirement->name,
                .location = rangeOfBase});
        return result;
    }
    diagnose(
        context,
        Diagnostics::MemberDoesNotMatchRequirementSignature{
            .member = getRangeToReport(membersWithName[0]),
            .memberText = requirement->name});
    return result;
}

} // namespace SlangRemastered
