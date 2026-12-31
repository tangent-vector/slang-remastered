// slang-remastered-conformances.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"

//
// # Checking Conformances and Finding Witnesses
//
// A struct states each interface that it conforms to as a base of its bases clause,
// and collection gives each base a declaration of its own: a *conformance*. This file
// implements the two analyses about a conformance, and the search for the witnesses
// that a reference to a generic declaration states:
//
// - `ConformanceTarget` computes the proposition that the conformance states: that the
//   type of the struct conforms to the interface that the base names.
// - `Satisfaction` computes the member of the struct that satisfies one requirement
//   of that interface.
// - `specializeGenericAtTypes` finds, for each constraint of a generic declaration,
//   the witness that the constraint holds for given types.
//
// The declarations of an interface are about a type that the source text of the
// interface does not name: its *conforming type*. A function of the interface that is
// called on an instance takes an instance of the conforming type. The conforming type
// is a parameter of the interface, beside the generic parameters of a generic
// interface, and the proposition of a conformance gives each of those parameters its
// argument: the type of the struct for the conforming type, and the generic arguments
// of the base for the generic parameters.
//
// A *requirement* of an interface is a member of the interface, and is stated in
// terms of the parameters of the interface. What a struct must provide for a
// requirement is the requirement at the arguments that the proposition gives those
// parameters. For `interface IBox<T> { func get() -> T; }` and
// `struct IntBox : IBox<Int>`, the requirement `get` has the function type
// `(IntBox) -> Int` for the struct, which is its *required type*, and a function `get`
// of the struct with that type satisfies it.
//
// The checker has no conversion between types yet, so a member satisfies a function
// requirement only when its type is the required type itself. The table of values
// holds one value for each type, so that test is a comparison of two values.
//
// A *witness* is a value that shows that a type conforms to an interface, and
// `hir.md` describes its two forms: the reference to a conformance of a struct, and
// the reference to the *witness parameter* that collection creates for the constraint
// that a generic type parameter states after its name. A reference to a generic
// declaration states a witness for each constraint of the declaration, after the types
// that the source text writes as generic arguments.
//

namespace SlangRemastered
{

bool isReferenceToInterface(const Value* value)
{
    if (!isValueOfClass(value, ValueClass::Path))
        return false;
    return getContentOfPath(value)->contentClass == DeclContentClass::Interface;
}

bool doesCheckerJudgeRequirement(const DeclBinding* requirement)
{
    // The binding of a generic function holds a generic content, so the class `Func`
    // on the content of a binding says that the function has no generic parameters.
    //
    SLANG_ASSERT(isRequirementOfInterface(requirement));
    return requirement->content->contentClass == DeclContentClass::Func;
}

namespace
{

/// Is the requirement of `requirement` the first requirement of its interface that the
/// checker does not judge?
///
bool isFirstRequirementThatCheckerDoesNotJudge(const DeclBinding* requirement)
{
    const DeclContent* interfaceContent = requirement->scope->owner;
    for (const DeclBinding* other : getRequirementsOfInterface(interfaceContent))
    {
        if (!doesCheckerJudgeRequirement(other))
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

/// Does the interface of `interfaceContent`, the content of an interface, state
/// bases?
///
bool doesInterfaceStateBases(const DeclContent* interfaceContent)
{
    SLANG_ASSERT(interfaceContent->contentClass == DeclContentClass::Interface);
    auto declaration = as<CSTInterfaceDeclaration>(interfaceContent->binding->syntaxNode);
    SLANG_ASSERT(declaration);
    return declaration->bases != nullptr;
}

/// Does `value` mention the declaration of `binding`: is `value`, or one of its
/// operands at any depth, the direct reference to that declaration?
///
bool doesValueMentionBinding(const Value* value, const DeclBinding* binding)
{
    if (value->valueClass == ValueClass::DirectDeclRef)
        return getBindingOfPath(value) == binding;
    for (const Value* operand : value->operands)
    {
        if (doesValueMentionBinding(operand, binding))
            return true;
    }
    return false;
}

/// Does `constraint`, the proposition of a constraint of a generic declaration,
/// mention a witness parameter of that declaration that has no witness yet?
///
/// `parameters` are the generic parameters of the declaration, and `hasArgument` says
/// for each of them, in their order, whether its generic argument is known.
///
bool doesConstraintWaitForWitness(
    const Value* constraint,
    ConstArrayView<const DeclBinding*> parameters,
    const List<bool>& hasArgument)
{
    for (Index i = 0; i < parameters.getCount(); i++)
    {
        if (hasArgument[i])
            continue;
        if (doesValueMentionBinding(constraint, parameters[i]))
            return true;
    }
    return false;
}

/// Does a declaration around `scope` state a `where` clause? The declarations around
/// a scope are the declaration that holds the scope and each declaration that this
/// one lies in.
///
bool doesDeclarationAroundScopeStateWhereClause(const Scope* scope)
{
    for (; scope; scope = scope->parent)
    {
        if (doesDeclarationStateWhereClause(scope->owner->binding->syntaxNode))
            return true;
    }
    return false;
}

/// Can code that looks up its names from `scope` name the type `type`, as far as the
/// generic type parameters go: is `type` anything but a generic type parameter of a
/// declaration that does not lie around `scope`?
///
bool canCodeOfScopeNameType(const Scope* scope, const Value* type)
{
    if (type->valueClass != ValueClass::DirectDeclRef)
        return true;
    const DeclBinding* binding = getBindingOfPath(type);
    if (binding->content->contentClass != DeclContentClass::GenericTypeParam)
        return true;
    for (; scope; scope = scope->parent)
    {
        if (scope == binding->scope)
            return true;
    }
    return false;
}

/// Does `scope` hold an extension that states bases?
///
bool doesScopeHoldExtensionWithBases(const Scope& scope)
{
    for (const DeclBinding* binding : scope.bindings)
    {
        auto extension = as<CSTExtensionDeclaration>(binding->syntaxNode);
        if (!extension)
            continue;
        if (extension->bases)
            return true;
    }
    return false;
}

/// Does the module whose code looks up its names from `scope`, or a module that it
/// imports, declare an extension that states bases?
///
bool doesModuleAroundScopeReachExtensionWithBases(const Scope* scope)
{
    // The member scope of a module is the outermost scope around each scope of the
    // module, and it names the member scopes of the modules that it imports.
    //
    const Scope* scopeOfModule = scope;
    while (scopeOfModule->parent)
        scopeOfModule = scopeOfModule->parent;
    if (doesScopeHoldExtensionWithBases(*scopeOfModule))
        return true;
    for (const Scope* importedScope : scopeOfModule->importedScopes)
    {
        if (doesScopeHoldExtensionWithBases(*importedScope))
            return true;
    }
    return false;
}

} // namespace

//
// ## The Analysis `ConformanceTarget`
//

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
    // of one whose base a diagnostic has already reported.
    //
    AnalysisResult result;
    result.value = m_values.getErrorValue();
    const CSTTerm* baseTerm = static_cast<const CSTTerm*>(binding->syntaxNode);
    const SourceRange rangeOfBase = getRangeOfNode(*context.tree, baseTerm);
    const Value* base = evaluateStaticTerm(context, baseTerm);
    if (isValueOfClass(base, ValueClass::ErrorValue))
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
                .inheritanceDecl = rangeOfBase});
        return result;
    }

    // An interface that states bases also requires what each of its bases requires,
    // and a type that conforms to it conforms to each of them. We do not read the
    // bases of an interface yet, so we cannot say what such a conformance has to
    // provide, or which propositions it proves.
    //
    if (doesInterfaceStateBases(getContentOfPath(base)))
    {
        diagnoseNotSupportedYet(
            context,
            "a conformance to an interface that states bases",
            rangeOfBase);
        return result;
    }

    // The conforming type is the struct as its own members see it. The reference to a
    // struct is a path: only the reference to a type alias can be the error value.
    //
    const Value* conformingType = getSelfReference(context, owner->binding);
    SLANG_ASSERT(isValueOfClass(conformingType, ValueClass::Path));
    result.value = m_values.getConformanceProposition(base, conformingType);
    return result;
}

//
// ## The Analysis `Satisfaction`
//

AnalysisResult Checker::computeSatisfaction(AnalysisRun& run)
{
    SLANG_ASSERT(run.key.analysis == Analysis::Satisfaction);
    const DeclBinding* conformance = run.key.binding;
    const DeclBinding* requirement = run.key.requirement;

    // Collection puts a conformance in the member scope of its struct, which is the
    // scope of the members that can satisfy a requirement.
    //
    CheckContext context;
    context.run = &run;
    context.scope = conformance->scope;
    context.tree = conformance->tree;

    // The fact is the error value when no member satisfies the requirement, and when
    // we cannot judge whether one does.
    //
    AnalysisResult result;
    result.value = m_values.getErrorValue();

    // A fact of `Satisfaction` has a key only when the fact of `ConformanceTarget`
    // about its conformance is a proposition, because the requirement of the key is
    // one of the requirements of the interface of that proposition.
    //
    const Value* proposition = requireFact(&run, Analysis::ConformanceTarget, conformance).value;
    SLANG_ASSERT(isValueOfClass(proposition, ValueClass::ConformanceProposition));

    // An interface can have many requirements that we do not judge, and a report for
    // each of them would say the same thing about the conformance. We report the
    // conformance once, for the first of those requirements.
    //
    if (!doesCheckerJudgeRequirement(requirement))
    {
        if (isFirstRequirementThatCheckerDoesNotJudge(requirement))
        {
            diagnoseNotSupportedYet(
                context,
                "a conformance to an interface with a requirement other than a function "
                "without generic parameters",
                getRangeOfNode(*context.tree, conformance->syntaxNode));
        }
        return result;
    }

    // The parser has reported a function that lacks its name, and no member of the
    // struct has the name of such a requirement.
    //
    if (requirement->name.getLength() == 0)
        return result;

    // A diagnostic has reported a requirement whose type has an error.
    //
    const Value* requiredType = getRequiredTypeOfRequirement(context, requirement, proposition);
    if (doesTypeHaveError(requiredType))
        return result;

    const DeclBinding* member =
        findMemberThatSatisfiesRequirement(context, requirement, proposition);
    if (!member)
    {
        reportRequirementWithoutMember(context, conformance, requirement, proposition);
        return result;
    }
    result.value = getReferenceFromInside(context, member);
    return result;
}

/// Get the *required type* of the requirement of `requirement` for the conformance
/// that states `proposition`: the type that a member of the conforming type must have
/// in order to satisfy the requirement.
///
/// `requirement` must be a requirement of the interface of `proposition`, and one that
/// the checker judges. The result has an error when the type of the requirement has
/// one, which a diagnostic has reported.
///
const Value* Checker::getRequiredTypeOfRequirement(
    const CheckContext& context,
    const DeclBinding* requirement,
    const Value* proposition)
{
    // The function type of the requirement is stated in terms of the parameters of
    // the interface, and the required type is that type at the arguments that the
    // proposition gives those parameters.
    //
    SLANG_ASSERT(doesCheckerJudgeRequirement(requirement));
    const Value* typeOfRequirement =
        requireFact(context.run, Analysis::Signature, requirement).value;
    return m_values.substituteArgumentsOfProposition(typeOfRequirement, proposition);
}

/// Does the member of `member` satisfy the requirement of `requirement` for the
/// conformance that states `proposition`?
///
/// `member` must be a member of the struct of the conformance that has the name of
/// the requirement. `requirement` must be a requirement of the interface of
/// `proposition`, and one that the checker judges.
///
bool Checker::doesMemberSatisfyRequirement(
    const CheckContext& context,
    const DeclBinding* member,
    const DeclBinding* requirement,
    const Value* proposition)
{
    // A member satisfies the requirement when it is a function without generic
    // parameters that is called in the same way as the requirement, on an instance or
    // on none, and that has the required type.
    //
    if (member->content->contentClass != DeclContentClass::Func)
        return false;
    if (getInstanceSourceOfCallable(member) != getInstanceSourceOfCallable(requirement))
        return false;

    // Two types with an error in the same place are one value, and neither says what
    // type the source text means, so no member satisfies a requirement whose required
    // type has an error.
    //
    const Value* requiredType = getRequiredTypeOfRequirement(context, requirement, proposition);
    if (doesTypeHaveError(requiredType))
        return false;
    return requireFact(context.run, Analysis::Signature, member).value == requiredType;
}

/// Find the member that satisfies the requirement of `requirement` for the conformance
/// that states `proposition`, among the members of the scope of `context`, which must
/// be the member scope of the struct of the conformance.
///
/// `requirement` must be a requirement of the interface of `proposition`, and one that
/// the checker judges. Returns null when no member satisfies it.
///
const DeclBinding* Checker::findMemberThatSatisfiesRequirement(
    const CheckContext& context,
    const DeclBinding* requirement,
    const Value* proposition)
{
    for (const DeclBinding* member : findBindingsWithName(*context.scope, requirement->name))
    {
        if (doesMemberSatisfyRequirement(context, member, requirement, proposition))
            return member;
    }
    return nullptr;
}

/// Does the conformance of `conformance` lack a member for a requirement that has the
/// name of `requirement` and that stands before `requirement` in their interface?
///
bool Checker::doesEarlierRequirementOfNameLackMember(
    const CheckContext& context,
    const DeclBinding* conformance,
    const DeclBinding* requirement)
{
    // The fact of `Satisfaction` about a requirement is the error value when no member
    // satisfies the requirement. The fact about a requirement asks only for the facts
    // about requirements that stand before it, so these requests form no cycle.
    //
    for (const DeclBinding* other : getRequirementsOfInterface(requirement->scope->owner))
    {
        if (other == requirement)
            return false;
        if (other->name != requirement->name)
            continue;
        AnalysisKey key;
        key.analysis = Analysis::Satisfaction;
        key.binding = conformance;
        key.requirement = other;
        if (isValueOfClass(requireFact(context.run, key).value, ValueClass::ErrorValue))
            return true;
    }
    SLANG_UNREACHABLE("a requirement is not among the requirements of its interface");
}

/// Does the member of `member` satisfy one of `requirements` for the conformance that
/// states `proposition`?
///
/// `member` must be a member of the struct of the conformance, and `requirements`
/// must be requirements of the interface of `proposition` that have the name of the
/// member.
///
bool Checker::doesMemberSatisfyAnyRequirement(
    const CheckContext& context,
    const DeclBinding* member,
    ConstArrayView<const DeclBinding*> requirements,
    const Value* proposition)
{
    for (const DeclBinding* requirement : requirements)
    {
        if (!doesCheckerJudgeRequirement(requirement))
            continue;
        if (doesMemberSatisfyRequirement(context, member, requirement, proposition))
            return true;
    }
    return false;
}

/// Report that no member satisfies the requirement of `requirement` for the
/// conformance of `conformance`, which states `proposition`, unless a diagnostic
/// already covers the mistake. The scope of `context` must be the member scope of the
/// struct of the conformance.
///
/// `requirement` must be a requirement of the interface of `proposition` that has a
/// name, that the checker judges, and whose required type has no error.
///
void Checker::reportRequirementWithoutMember(
    const CheckContext& context,
    const DeclBinding* conformance,
    const DeclBinding* requirement,
    const Value* proposition)
{
    // Several requirements of an interface can have one name, as overloaded functions
    // do, and a struct that lacks a member for one of them usually lacks the others
    // for the same reason. One report therefore stands for all the requirements of a
    // name: the first of them that no member satisfies gets it.
    //
    if (doesEarlierRequirementOfNameLackMember(context, conformance, requirement))
        return;

    // A function whose type has an error could be the one that the struct means for
    // the requirement, and a diagnostic has reported its type, so we report nothing
    // more. A generic function could satisfy the requirement at generic arguments
    // that the required type implies, when it is called in the same way as the
    // requirement, and we do not infer such arguments here yet.
    //
    const ConstArrayView<const DeclBinding*> membersWithName =
        findBindingsWithName(*context.scope, requirement->name);
    const InstanceSource instanceSource = getInstanceSourceOfCallable(requirement);
    const DeclBinding* firstGenericFunction = nullptr;
    for (const DeclBinding* member : membersWithName)
    {
        if (getLeafContent(member)->contentClass != DeclContentClass::Func)
            continue;
        if (doesTypeHaveError(requireFact(context.run, Analysis::Signature, member).value))
            return;
        if (firstGenericFunction)
            continue;
        if (member->content->contentClass != DeclContentClass::Generic)
            continue;
        if (getInstanceSourceOfCallable(member) == instanceSource)
            firstGenericFunction = member;
    }
    if (firstGenericFunction)
    {
        diagnoseNotSupportedYet(
            context,
            "a generic function as the member that satisfies a requirement of an interface",
            getRangeToReport(firstGenericFunction));
        return;
    }

    // A requirement with a body is satisfied by that body, which we do not check yet.
    //
    const SourceRange rangeOfBase = getRangeOfNode(*context.tree, conformance->syntaxNode);
    if (doesFunctionRequirementHaveBody(requirement))
    {
        StringBuilder construct;
        construct << "a conformance that uses the body of the function '" << requirement->name
                  << "' of an interface";
        diagnoseNotSupportedYet(context, construct.produceString(), rangeOfBase);
        return;
    }

    // The struct has no member with the name of the requirement, or members with the
    // name of which none is what the requirement asks for. A member that satisfies
    // another requirement of the name is not at fault, so we point at the first member
    // that satisfies none.
    //
    const ConstArrayView<const DeclBinding*> requirementsWithName =
        findBindingsWithName(*requirement->scope, requirement->name);
    for (const DeclBinding* member : membersWithName)
    {
        if (doesMemberSatisfyAnyRequirement(context, member, requirementsWithName, proposition))
            continue;
        diagnose(
            context,
            Diagnostics::MemberDoesNotMatchRequirementSignature{
                .member = getRangeToReport(member),
                .memberText = requirement->name});
        return;
    }

    // Without such a member, the struct lacks a member for the requirement.
    //
    StringBuilder textOfType;
    appendValue(textOfType, getConformingTypeOfConformanceProposition(proposition));
    diagnose(
        context,
        Diagnostics::TypeDoesntImplementInterfaceRequirement{
            .type = textOfType.produceString(),
            .member = requirement->name,
            .location = rangeOfBase});
}

//
// ## Witnesses
//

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
    const SourceRange rangeOfTerm = getRangeOfNode(*context.tree, term);
    if (!isReferenceToInterface(constraint))
    {
        StringBuilder textOfConstraint;
        appendValue(textOfConstraint, constraint);
        diagnose(
            context,
            Diagnostics::InvalidTypeForConstraint{
                .type = textOfConstraint.produceString(),
                .typeExp = rangeOfTerm});
        return m_values.getErrorValue();
    }

    // A type that conforms to an interface that states bases conforms to each of
    // those bases as well, and has their requirements as members. We do not read the
    // bases of an interface yet, so we cannot say what such a constraint gives its
    // type parameter.
    //
    if (doesInterfaceStateBases(getContentOfPath(constraint)))
    {
        diagnoseNotSupportedYet(
            context,
            "a constraint that names an interface that states bases",
            rangeOfTerm);
        return m_values.getErrorValue();
    }

    const Value* constrainedType =
        getReferenceFromInside(context, getTypeParamOfWitnessParam(binding));
    return m_values.getConformanceProposition(constraint, constrainedType);
}

const Value* Checker::findWitnessOfTypeParameter(const CheckContext& context, const Value* type)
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
    // The proposition that a witness proves is the classifier of the witness. The
    // fact of `Signature` about a witness parameter states it, and so does the fact
    // of `ConformanceTarget` about a conformance, each in terms of the generic
    // parameters that its declaration can name.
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
    SLANG_ASSERT(isReferenceToInterface(getInterfaceOfConformanceProposition(proposition)));
    const Value* conformingType = getConformingTypeOfConformanceProposition(proposition);
    SLANG_ASSERT(!doesTypeHaveError(conformingType));

    // A generic type parameter conforms to the interface of the constraint that it
    // states, and to no other interface. A constraint with an error could name the
    // interface of the proposition, and a diagnostic has reported it.
    //
    if (const Value* witness = findWitnessOfTypeParameter(context, conformingType))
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
    const DeclBinding* conformanceBeingComputed = nullptr;
    for (const DeclBinding* member : contentOfType->memberScope->bindings)
    {
        if (member->content->contentClass != DeclContentClass::Conformance)
            continue;

        // The search can run while the analysis of one of these conformances does:
        // the base of a conformance can name a generic type that takes a witness
        // about this very struct, as the base `J<V<S>>` of `struct S` does for
        // `struct V<T : I>`. The proposition of that conformance is not known yet, so
        // we look at the other conformances before we ask for it.
        //
        AnalysisKey key;
        key.analysis = Analysis::ConformanceTarget;
        key.binding = member;
        if (m_compileScope.analyses.getStateOfEntry(key) == AnalysisEntryState::Running)
        {
            if (!conformanceBeingComputed)
                conformanceBeingComputed = member;
            continue;
        }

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

    // No other conformance is the witness, so only the conformance whose proposition
    // is being computed could be. That proposition then depends on itself, and the
    // request for it reports the cycle.
    //
    if (conformanceBeingComputed)
    {
        requireFact(context.run, Analysis::ConformanceTarget, conformanceBeingComputed);
        return m_values.getErrorValue();
    }
    return nullptr;
}

/// Get the noun phrase with which a report names a statement of conformance that the
/// checker does not read yet and that could state `proposition`, a conformance
/// proposition whose operands have no error, for code that looks up its names from
/// the scope of `context`. Returns null when the code can reach no such statement.
///
/// The checker reads the bases of a struct and the constraint that a generic type
/// parameter states after its name. When `findWitness` finds no witness among those,
/// the proposition can still hold by a statement of another form, and the checker
/// then cannot say that the conforming type does not conform.
///
const char* Checker::findUnreadStatementOfConformance(
    const CheckContext& context,
    const Value* proposition)
{
    const Value* conformingType = getConformingTypeOfConformanceProposition(proposition);

    // An enum states the interfaces that it conforms to among its bases.
    //
    if (isValueOfClass(conformingType, ValueClass::Path))
    {
        const DeclBinding* binding = getContentOfPath(conformingType)->binding;
        auto enumDeclaration = as<CSTEnumDeclaration>(binding->syntaxNode);
        if (enumDeclaration && enumDeclaration->bases)
            return "a conformance that the bases of an enum state";
    }

    // A `where` clause states that a type conforms to an interface for the code of
    // its declaration. Such a clause can only be about a type that it can name, and
    // it cannot name a generic type parameter of a declaration that it does not lie
    // in, as the type parameter of another candidate of a call is.
    //
    if (doesDeclarationAroundScopeStateWhereClause(context.scope))
    {
        if (canCodeOfScopeNameType(context.scope, conformingType))
            return "a conformance that a `where` clause states";
    }

    // An extension states, among its bases, interfaces that the type that it extends
    // conforms to. We do not compute which type an extension extends yet, so an
    // extension with bases that the code can reach could be about any type.
    //
    if (doesModuleAroundScopeReachExtensionWithBases(context.scope))
        return "a conformance that the bases of an extension state";
    return nullptr;
}

SpecializationOfGeneric Checker::specializeGenericAtTypes(
    const CheckContext& context,
    const Value* generic,
    ConstArrayView<const Value*> typeArguments)
{
    // The parameter scope of a generic declaration holds its declared parameters, and
    // after them a witness parameter for each constraint. A reference to what the
    // declaration wraps states an argument for each of them. Until we have found the
    // witness of a constraint, the witness parameter itself stands in its place among
    // the arguments.
    //
    const DeclContent* genericContent = getContentOfPath(generic);
    SLANG_ASSERT(genericContent->contentClass == DeclContentClass::Generic);
    const ConstArrayView<const DeclBinding*> parameters = genericContent->parameterScope->bindings;
    const Index parameterCount = parameters.getCount();
    const Index declaredParameterCount = getDeclaredParamsOfGeneric(genericContent).getCount();
    SLANG_ASSERT(typeArguments.getCount() == declaredParameterCount);

    List<const Value*> arguments;
    List<bool> hasArgument;
    for (const Value* typeArgument : typeArguments)
    {
        arguments.add(typeArgument);
        hasArgument.add(true);
    }
    for (Index i = declaredParameterCount; i < parameterCount; i++)
    {
        arguments.add(m_values.getDirectDeclRef(parameters[i]));
        hasArgument.add(false);
    }

    // A constraint is stated in terms of the generic parameters that the declaration
    // can name, and its witness proves the constraint at the arguments of the
    // reference. A constraint can mention the witness parameter of another constraint
    // of the declaration: in `func f<T : I, U : J<V<T>>>()`, with `struct V<X : I>`,
    // the type `V<T>` states the witness that `T` conforms to `I`. The witness of such
    // a constraint proves it at the witness that we find for the other constraint, so
    // we find the witnesses in the order of those dependencies. Each pass over the
    // constraints finds the witness of each constraint that mentions no witness
    // parameter that is still without one.
    //
    SpecializationOfGeneric specialization;
    Index countOfWitnessesToFind = parameterCount - declaredParameterCount;
    while (countOfWitnessesToFind != 0)
    {
        const Index countBeforePass = countOfWitnessesToFind;
        for (Index i = declaredParameterCount; i < parameterCount; i++)
        {
            if (hasArgument[i])
                continue;
            const Value* constraint =
                requireFact(context.run, Analysis::Signature, parameters[i]).value;
            if (isValueOfClass(constraint, ValueClass::ErrorValue))
            {
                specialization.kind = SpecializationOfGeneric::Kind::BlockedByError;
                return specialization;
            }
            if (doesConstraintWaitForWitness(constraint, parameters, hasArgument))
                continue;

            // The reference with the arguments that we know so far gives the
            // constraint each argument that it mentions.
            //
            const Value* referenceSoFar = m_values.getSpecializedValue(
                generic,
                makeConstArrayView(arguments.getBuffer(), arguments.getCount()));
            const Value* proposition =
                m_values.substituteArgumentsOfPath(constraint, referenceSoFar);
            const Value* witness = findWitness(context, proposition);
            if (!witness)
            {
                // Without a witness, the constraint does not hold, unless a statement
                // that we do not read could be what makes it hold.
                //
                specialization.unsupportedConstruct =
                    findUnreadStatementOfConformance(context, proposition);
                if (specialization.unsupportedConstruct)
                {
                    specialization.kind = SpecializationOfGeneric::Kind::NotSupported;
                    return specialization;
                }
                specialization.kind = SpecializationOfGeneric::Kind::LacksWitness;
                specialization.unmetConstraint.witnessParam = parameters[i];
                specialization.unmetConstraint.proposition = proposition;
                return specialization;
            }
            if (isValueOfClass(witness, ValueClass::ErrorValue))
            {
                specialization.kind = SpecializationOfGeneric::Kind::BlockedByError;
                return specialization;
            }
            arguments[i] = witness;
            hasArgument[i] = true;
            countOfWitnessesToFind--;
        }

        // Each pass finds a witness, because the constraints of a declaration do not
        // depend on one another in a cycle. The proposition of a constraint mentions
        // the witness parameter of another constraint only where the checker found
        // that parameter as a witness while it computed the proposition, and for that
        // it read the proposition of the other constraint. A proposition that needs
        // itself in that way is the error value, with which the pass above ends.
        //
        SLANG_ASSERT(countOfWitnessesToFind != countBeforePass);
    }

    specialization.kind = SpecializationOfGeneric::Kind::Specialized;
    specialization.reference = m_values.getSpecializedValue(
        generic,
        makeConstArrayView(arguments.getBuffer(), arguments.getCount()));
    return specialization;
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

void Checker::reportMemberOfInterfaceWithoutWitness(const CheckContext& context, SourceRange range)
{
    diagnoseNotSupportedYet(
        context,
        "a member of an interface without a type that conforms to the interface",
        range);
}

void Checker::reportRequirementNamedInsideInterface(const CheckContext& context, SourceRange range)
{
    diagnoseNotSupportedYet(
        context,
        "a use of a member of an interface by its name inside the interface",
        range);
}

} // namespace SlangRemastered
