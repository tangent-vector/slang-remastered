// slang-remastered-conformances.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"

//
// # Checking Conformances and Finding Witnesses
//
// A struct states each interface that it conforms to as a base of its bases clause,
// and collection gives each base a declaration of its own: a *conformance*. This file
// implements the two analyses about a conformance, and what the rest of the checker
// needs in order to work with witnesses:
//
// - `ConformanceTarget` computes the proposition that the conformance states: that the
//   type of the struct conforms to the interface that the base names.
// - `Satisfaction` computes what the struct provides for one requirement of that
//   interface: the function that satisfies a requirement that is a function, the type
//   that satisfies an associated type, or the witness that satisfies a conformance
//   requirement.
// - `getPropositionOfWitnessParam` and `getPropositionOfConformanceRequirement`
//   compute the propositions that the analysis `Signature` asks for.
// - `findWitness` finds the witness of a proposition, and `specializeGenericAtTypes`
//   finds, for each constraint of a generic declaration, the witness that the
//   constraint holds for given types.
// - `findMembersThroughWitnesses` finds the members that a generic type parameter or
//   an associated type has through its witnesses.
// - `substituteArgumentsOfPath`, `substituteArgumentsOfWitness` and
//   `getRequirementThroughConformance` make the substitutions that read the facts of
//   `Satisfaction`.
//
// The declarations of an interface are about a type that no declaration of the
// source text declares: its *conforming type*, which the code of the interface names
// `This`. A function of the interface that is called on an instance takes an instance
// of the conforming type. The conforming type is a parameter of the interface, beside
// the generic parameters of a generic interface, and the proposition of a conformance
// gives each of those parameters its argument: the type of the struct for the
// conforming type, and the generic arguments of the base for the generic parameters.
//
// A *requirement* of an interface is something that a type provides in order to
// conform to the interface. Each member of the interface is a requirement, and a
// requirement is stated in terms of the parameters of the interface. What a struct
// must provide for a requirement is the requirement at the arguments that the
// proposition gives those parameters. For `interface IBox<T> { func get() -> T; }` and
// `struct IntBox : IBox<Int>`, the requirement `get` has the function type
// `(IntBox) -> Int` for the struct, which is its *required type*, and a function `get`
// of the struct with that type satisfies it.
//
// The checker has no conversion between types yet, so a member satisfies a function
// requirement only when its type is the required type itself. The table of values
// holds one value for each type, so that test is a comparison of two values.
//
// An *associated type* is a requirement that a conforming type name a type, as
// `associatedtype Element;` is for an interface of containers. A struct satisfies it
// with a member of that name that is a type: a struct, an enum or a type alias without
// generic parameters. The declarations of the interface use the associated type as a
// type, so the required type of a function can depend on what satisfies an associated
// type.
//
// A base of an associated type, as in `associatedtype Element : IShape;`, states a
// requirement of its own, a *conformance requirement*: that the type which satisfies
// the associated type conform to the interface of the base. Collection gives each
// such base a declaration of its own, and a struct satisfies it with a witness that
// its type for the associated type conforms to that interface.
//
// A base of an interface, as in `interface ISolid : IShape`, states a conformance
// requirement as well: that the conforming type conform to the interface of the
// base. A struct satisfies it with a witness that its own type conforms to that
// interface, and a type that conforms to the interface has the requirements of the
// base through the conformance requirement.
//
// A *witness* is a value that shows that a type conforms to an interface, and
// `hir.md` describes its forms. The reference to a conformance of a struct is one.
// The others are *abstract witnesses*:
//
// - The reference to the *witness parameter* that collection creates for the
//   constraint that a generic type parameter states after its name
// - The reference to the *self witness parameter* of an interface, which stands for
//   the witness that the conforming type conforms to the interface
// - The reference to a conformance requirement through an abstract witness, which
//   shows that an associated type conforms to the interface of its base, or that the
//   conforming type of that witness conforms to a base of its interface
//
// A reference to a generic declaration states a witness for each constraint of the
// declaration, after the types that the source text writes as generic arguments.
//
// A reference to a requirement through an abstract witness is a value of its own: for
// `func f<T : IBox>`, the type `T.Element` is the associated type `Element` through
// the witness parameter of `T`. The declarations of an interface reach its
// requirements in the same way, through the *self witness* of the interface, which
// `hir.md` describes. When a substitution gives the witness parameter of such a
// reference a conformance of a struct, the reference becomes what the struct provides
// for the requirement. The table of values reads no facts, so the checker passes each
// substitution a `RequirementReducerOfChecker`, which reads that from the fact of
// `Satisfaction`.
//
// What a struct provides for a requirement can itself name a requirement through a
// conformance, so one such *reduction* can need another, and nothing in the language
// keeps a chain of reductions from being endless. `getRequirementThroughConformance`
// keeps the reductions that are in progress, and reports a reduction that needs
// itself and a chain that is longer than a fixed limit.
//

namespace SlangRemastered
{

bool isReferenceToInterface(const Value* value)
{
    if (!isValueOfClass(value, ValueClass::Path))
        return false;
    return getContentOfPath(value)->contentClass == DeclContentClass::Interface;
}

/// Is the requirement of `requirement` a function that the checker judges: a function
/// without generic parameters?
///
static bool isFunctionThatCheckerJudges(const DeclBinding* requirement)
{
    // The binding of a generic function holds a generic content, so the class `Func`
    // on the content of a binding says that the function has no generic parameters.
    //
    return requirement->content->contentClass == DeclContentClass::Func;
}

bool doesCheckerJudgeRequirement(const DeclBinding* requirement)
{
    SLANG_ASSERT(isRequirementOfInterface(requirement));
    if (isFunctionThatCheckerJudges(requirement))
        return true;
    switch (requirement->content->contentClass)
    {
    // A `where` clause of an associated type states constraints that we do not read
    // yet, so we cannot say which types satisfy such an associated type.
    //
    case DeclContentClass::AssociatedType:
        return getRequirementClausesOfDeclaration(requirement->syntaxNode).getCount() == 0;

    // A base of the interface states something about the conforming type, which we
    // always judge. A base of an associated type states something about the type
    // that satisfies the associated type, so we judge it exactly when we judge the
    // associated type.
    //
    case DeclContentClass::ConformanceRequirement:
        if (isConformanceRequirementOfBaseOfInterface(requirement))
            return true;
        return doesCheckerJudgeRequirement(getAssociatedTypeOfConformanceRequirement(requirement));

    default:
        return false;
    }
}

namespace
{

/// Is the declaration of `binding` a struct, an enum or a type alias that has no
/// generic parameters, so that its name alone is a type?
///
bool isNonGenericTypeDeclaration(const DeclBinding* binding)
{
    // The binding of a generic declaration holds a generic content, so the class of
    // the content of the binding itself says that the declaration is not generic.
    //
    switch (binding->content->contentClass)
    {
    case DeclContentClass::Struct:
    case DeclContentClass::Enum:
    case DeclContentClass::TypeAlias:
        return true;
    default:
        return false;
    }
}

/// Find the first member of `scope`, the member scope of a struct, that has the name
/// `name` and that can satisfy an associated type: a struct, an enum or a type alias
/// without generic parameters. Returns null when the scope holds no such member.
///
const DeclBinding* findNonGenericTypeDeclaration(const Scope& scope, UnownedStringSlice name)
{
    for (const DeclBinding* member : findBindingsWithName(scope, name))
    {
        if (isNonGenericTypeDeclaration(member))
            return member;
    }
    return nullptr;
}

/// Get the range of the base that states the conformance `conformance`, at which a
/// report about the conformance as a whole points.
///
SourceRange getRangeOfConformance(const StatedConformance& conformance)
{
    return getRangeOfNode(*conformance.binding->tree, conformance.binding->syntaxNode);
}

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

/// Does a declaration around `scope` state a `where` clause without a witness
/// parameter, which the checker does not read? The declarations around a scope are
/// the declaration that holds the scope and each declaration that this one lies in.
///
bool doesDeclarationAroundScopeStateWhereClauseWithoutWitnessParam(const Scope* scope)
{
    for (; scope; scope = scope->parent)
    {
        if (doesDeclarationStateWhereClauseWithoutWitnessParam(scope->owner->binding))
            return true;
    }
    return false;
}

/// Can code that looks up its names from `scope` name the type `type`, as far as the
/// generic parameters go?
///
/// Such code cannot name a generic type parameter of a declaration that does not lie
/// around `scope`, and it cannot name an associated type of such a type parameter. We
/// take it that the code can name every other type.
///
bool canCodeOfScopeNameType(const Scope* scope, const Value* type)
{
    // A type is an associated type of a type parameter through an abstract witness,
    // and the root of that witness is the witness parameter of a constraint. That
    // witness parameter stands in the parameter scope of the declaration that states
    // the constraint, which is the declaration whose code can name the associated
    // type through it. So either kind of type leads to the parameter scope of the
    // declaration whose code can name it.
    //
    const Scope* parameterScope = nullptr;
    switch (type->valueClass)
    {
    case ValueClass::DirectDeclRef:
        if (getBindingOfPath(type)->content->contentClass == DeclContentClass::GenericTypeParam)
            parameterScope = getBindingOfPath(type)->scope;
        break;

    case ValueClass::DynamicMemberRef:
        parameterScope = getBindingOfPath(getRootOfAbstractWitness(getBaseOfPath(type)))->scope;
        break;

    default:
        break;
    }
    if (!parameterScope)
        return true;
    for (; scope; scope = scope->parent)
    {
        if (scope == parameterScope)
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
    const DeclBinding* requirement = run.key.requirement;

    // Collection puts a conformance in the member scope of its struct, which is the
    // scope of the members that can satisfy a requirement with a name.
    //
    CheckContext context;
    context.run = &run;
    context.scope = run.key.binding->scope;
    context.tree = run.key.binding->tree;

    // The fact is the error value when the struct provides nothing for the
    // requirement, and when we cannot judge whether it does.
    //
    AnalysisResult result;
    result.value = m_values.getErrorValue();

    // A fact of `Satisfaction` has a key only when the fact of `ConformanceTarget`
    // about its conformance is a proposition, because the requirement of the key is
    // one of the requirements of the interface of that proposition.
    //
    StatedConformance conformance;
    conformance.binding = run.key.binding;
    conformance.proposition =
        requireFact(&run, Analysis::ConformanceTarget, conformance.binding).value;
    SLANG_ASSERT(isValueOfClass(conformance.proposition, ValueClass::ConformanceProposition));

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
                "a conformance to an interface with a member that is neither a function "
                "without generic parameters nor an associated type without a `where` clause",
                getRangeOfConformance(conformance));
        }
        return result;
    }

    // What satisfies a conformance requirement is a witness. The requirement has no
    // name, so this test stands before the one for a requirement that lacks its name.
    //
    if (requirement->content->contentClass == DeclContentClass::ConformanceRequirement)
    {
        result.value =
            computeSatisfactionOfConformanceRequirement(context, conformance, requirement);
        return result;
    }

    // The parser has reported a requirement that lacks its name, and no member of the
    // struct has the name of such a requirement.
    //
    if (requirement->name.getLength() == 0)
        return result;

    // What satisfies an associated type is a type, and what satisfies a requirement
    // that is a function is a function of the struct.
    //
    if (requirement->content->contentClass == DeclContentClass::AssociatedType)
        result.value = computeSatisfactionOfAssociatedType(context, conformance, requirement);
    else
        result.value = computeSatisfactionOfFunctionRequirement(context, conformance, requirement);
    return result;
}

/// Get the fact of `Satisfaction` about the conformance of `conformance` and the
/// requirement of `requirement`, as `requireFact` gives it to the run of `context`.
///
const Value* Checker::requireSatisfaction(
    const CheckContext& context,
    const DeclBinding* conformance,
    const DeclBinding* requirement)
{
    AnalysisKey key;
    key.analysis = Analysis::Satisfaction;
    key.binding = conformance;
    key.requirement = requirement;
    return requireFact(context.run, key).value;
}

/// Report that the member of `member`, a member of a struct that has the name
/// `nameOfRequirement`, is not what a requirement of that name asks for.
///
void Checker::reportMemberThatDoesNotMatchRequirement(
    const CheckContext& context,
    const DeclBinding* member,
    UnownedStringSlice nameOfRequirement)
{
    diagnose(
        context,
        Diagnostics::MemberDoesNotMatchRequirementSignature{
            .member = getRangeToReport(member),
            .memberText = nameOfRequirement});
}

/// Report that the struct of the conformance `conformance` has no member for a
/// requirement with the name `nameOfRequirement`.
///
void Checker::reportStructWithoutMemberForRequirement(
    const CheckContext& context,
    const StatedConformance& conformance,
    UnownedStringSlice nameOfRequirement)
{
    StringBuilder textOfType;
    appendValue(textOfType, getConformingTypeOfConformanceProposition(conformance.proposition));
    diagnose(
        context,
        Diagnostics::TypeDoesntImplementInterfaceRequirement{
            .type = textOfType.produceString(),
            .member = nameOfRequirement,
            .location = getRangeOfConformance(conformance)});
}

//
// ### Conformance Requirements
//

/// Get the *required proposition* of the conformance requirement of `requirement` for
/// the conformance `conformance`: the proposition that the type with which the struct
/// satisfies the associated type of the requirement conforms to the interface of the
/// requirement. The scope of `context` must be the member scope of the struct of the
/// conformance.
///
/// `requirement` must be a conformance requirement of the interface of the
/// conformance.
///
/// Returns the error value when a diagnostic has reported one of the following:
///
/// - The base that states the requirement has an error.
/// - The struct lacks the associated type of the requirement, or another associated
///   type that the base names.
///
const Value* Checker::getRequiredPropositionOfConformanceRequirement(
    const CheckContext& context,
    const StatedConformance& conformance,
    const DeclBinding* requirement)
{
    // The fact of `Signature` about the requirement is the proposition that its base
    // states about its associated type, in terms of the parameters of the interface.
    // What the struct has to show is that proposition at the conformance, in which
    // the type that satisfies the associated type stands for the associated type.
    //
    SLANG_ASSERT(requirement->content->contentClass == DeclContentClass::ConformanceRequirement);
    const Value* propositionOfRequirement =
        requireFact(context.run, Analysis::Signature, requirement).value;
    if (isValueOfClass(propositionOfRequirement, ValueClass::ErrorValue))
        return m_values.getErrorValue();

    // The substitution gives the error value when the struct provides nothing for an
    // associated type that the proposition names.
    //
    return substituteArgumentsOfWitness(
        context,
        propositionOfRequirement,
        getReferenceFromInside(context, conformance.binding),
        conformance.proposition);
}

/// Does the struct of the conformance `conformance` lack a witness for the
/// conformance requirement of `requirement`: does `findWitness` find none for the
/// required proposition of the requirement?
///
/// `requirement` must be a conformance requirement of the interface of the
/// conformance. Returns false when a diagnostic has reported why the search has no
/// answer: the required proposition is the error value, or `findWitness` returns the
/// error value.
///
bool Checker::doesConformanceLackWitnessForRequirement(
    const CheckContext& context,
    const StatedConformance& conformance,
    const DeclBinding* requirement)
{
    const Value* requiredProposition =
        getRequiredPropositionOfConformanceRequirement(context, conformance, requirement);
    if (isValueOfClass(requiredProposition, ValueClass::ErrorValue))
        return false;
    return findWitness(context, requiredProposition) == nullptr;
}

/// Get the conformance requirements that the bases clause which states the
/// conformance requirement of `requirement` states, in the order of its bases: those
/// of the bases of the interface, or those of one associated type.
///
static ConstArrayView<const DeclBinding*> getConformanceRequirementsOfSameBasesClause(
    const DeclBinding* requirement)
{
    if (isConformanceRequirementOfBaseOfInterface(requirement))
        return getConformanceRequirementsOfBasesOfInterface(requirement->scope->owner);
    return getConformanceRequirementsOfAssociatedType(
        getAssociatedTypeOfConformanceRequirement(requirement));
}

/// Does the struct of the conformance `conformance` lack a witness for a conformance
/// requirement that the bases clause of `requirement` states and that stands before
/// `requirement` in their interface?
///
/// `requirement` must be a conformance requirement of the interface of the
/// conformance.
///
bool Checker::doesEarlierConformanceRequirementLackWitness(
    const CheckContext& context,
    const StatedConformance& conformance,
    const DeclBinding* requirement)
{
    // We search again for the witness of each earlier requirement, and do not read
    // the fact of `Satisfaction` about it. That fact is the error value for a
    // requirement that lacks a witness, and also for one whose base has a diagnostic
    // of its own, which says nothing about a later base.
    //
    for (const DeclBinding* other : getConformanceRequirementsOfSameBasesClause(requirement))
    {
        if (other == requirement)
            return false;
        if (doesConformanceLackWitnessForRequirement(context, conformance, other))
            return true;
    }
    SLANG_UNREACHABLE("a conformance requirement is not among those of its bases clause");
}

/// Compute the fact of `Satisfaction` about the conformance `conformance` and the
/// conformance requirement of `requirement`: a witness of the required proposition of
/// the requirement. The scope of `context` must be the member scope of the struct of
/// the conformance.
///
/// `requirement` must be a conformance requirement of the interface of the
/// conformance.
///
/// Returns the error value, after a report, when `findWitness` finds no witness of
/// the required proposition, unless the report for an earlier conformance requirement
/// of the same bases clause covers the mistake. Returns the error value without a
/// report when the required proposition is the error value, and when `findWitness`
/// returns the error value. A diagnostic has reported the cause of each.
///
const Value* Checker::computeSatisfactionOfConformanceRequirement(
    const CheckContext& context,
    const StatedConformance& conformance,
    const DeclBinding* requirement)
{
    const Value* requiredProposition =
        getRequiredPropositionOfConformanceRequirement(context, conformance, requirement);
    if (isValueOfClass(requiredProposition, ValueClass::ErrorValue))
        return m_values.getErrorValue();

    const Value* witness = findWitness(context, requiredProposition);
    if (witness)
        return witness;

    // The reports below name the conformance, or the member that satisfies the
    // associated type, and not the base that lacks a witness, so a report for a
    // second base of one bases clause would repeat the first. The first conformance
    // requirement of a bases clause that lacks a witness therefore gets the report.
    //
    if (doesEarlierConformanceRequirementLackWitness(context, conformance, requirement))
        return m_values.getErrorValue();

    // A struct that conforms to an interface conforms to each base of the interface
    // as well, whether or not it states that base itself. We find the witness only
    // of a base that the struct states, because the HIR has no declaration yet for
    // a conformance that a struct states by way of another.
    //
    if (isConformanceRequirementOfBaseOfInterface(requirement))
    {
        diagnoseNotSupportedYet(
            context,
            "a conformance to an interface with a base that the struct does not state itself",
            getRangeOfConformance(conformance));
        return m_values.getErrorValue();
    }

    // Without a witness, the type does not conform, unless a statement that we do
    // not read could be what makes it conform.
    //
    if (const char* construct = findUnreadStatementOfConformance(context, requiredProposition))
    {
        diagnoseNotSupportedYet(context, construct, getRangeOfConformance(conformance));
        return m_values.getErrorValue();
    }

    // The member of the struct that satisfies the associated type is what does not
    // meet the requirement. The struct has such a member, because the required
    // proposition is the error value for a struct that has none.
    //
    const DeclBinding* associatedType = getAssociatedTypeOfConformanceRequirement(requirement);
    const DeclBinding* member = findNonGenericTypeDeclaration(*context.scope, associatedType->name);
    SLANG_ASSERT(member);
    reportMemberThatDoesNotMatchRequirement(context, member, associatedType->name);
    return m_values.getErrorValue();
}

//
// ### Associated Types
//

/// Compute the fact of `Satisfaction` about the conformance `conformance` and the
/// associated type of `requirement`: the type that the member with the name of the
/// associated type declares or names, among the members of the struct of the
/// conformance. The scope of `context` must be the member scope of that struct.
///
/// `requirement` must be an associated type of the interface of the conformance that
/// has a name and that the checker judges.
///
/// Returns the error value, after a report, when no member of the struct is such a
/// type, unless the report for an earlier requirement of the same name covers the
/// mistake. Returns the error value without a report when the member is a type alias
/// whose type a diagnostic has reported.
///
const Value* Checker::computeSatisfactionOfAssociatedType(
    const CheckContext& context,
    const StatedConformance& conformance,
    const DeclBinding* requirement)
{
    SLANG_ASSERT(requirement->content->contentClass == DeclContentClass::AssociatedType);
    SLANG_ASSERT(requirement->name.getLength() != 0);

    // The reference to a struct or to an enum is the type that it declares, and the
    // normal form of the reference to a type alias is the type that the alias names.
    // A generic declaration names a type only at generic arguments, and an associated
    // type takes none.
    //
    const UnownedStringSlice name = requirement->name;
    if (const DeclBinding* member = findNonGenericTypeDeclaration(*context.scope, name))
        return getReferenceFromInside(context, member);

    // One report stands for all the requirements of a name, as it does for the
    // functions of an interface: the first of them that the struct does not satisfy
    // gets it.
    //
    if (doesEarlierRequirementOfNameLackMember(context, conformance.binding, requirement))
        return m_values.getErrorValue();

    // A member with the name that is no such type is not what the associated type
    // asks for, so we point at the first of them.
    //
    const ConstArrayView<const DeclBinding*> membersWithName =
        findBindingsWithName(*context.scope, name);
    if (membersWithName.getCount() != 0)
    {
        reportMemberThatDoesNotMatchRequirement(context, membersWithName[0], name);
        return m_values.getErrorValue();
    }

    // The struct has no member with the name, so no member is at fault, and the
    // report points at the base that states the conformance.
    //
    reportStructWithoutMemberForRequirement(context, conformance, name);
    return m_values.getErrorValue();
}

//
// ### Functions
//

/// Compute the fact of `Satisfaction` about the conformance `conformance` and the
/// function of `requirement`: the reference to the function of the struct of the
/// conformance that satisfies the requirement. The scope of `context` must be the
/// member scope of that struct.
///
/// `requirement` must be a function of the interface of the conformance that has a
/// name and that the checker judges.
///
/// Returns the error value, after a report, when no member satisfies the
/// requirement, unless a diagnostic already covers the mistake. Returns the error
/// value without a report when the required type of the requirement has an error,
/// which a diagnostic has reported.
///
const Value* Checker::computeSatisfactionOfFunctionRequirement(
    const CheckContext& context,
    const StatedConformance& conformance,
    const DeclBinding* requirement)
{
    // A diagnostic has reported a requirement whose type has an error. The required
    // type also has an error when it mentions an associated type that the struct does
    // not satisfy, which the analysis of the fact about that associated type has
    // reported.
    //
    const Value* requiredType =
        getRequiredTypeOfFunctionRequirement(context, conformance, requirement);
    if (doesTypeHaveError(requiredType))
        return m_values.getErrorValue();

    const DeclBinding* member =
        findMemberThatSatisfiesFunctionRequirement(context, conformance, requirement);
    if (!member)
    {
        reportFunctionRequirementWithoutMember(context, conformance, requirement);
        return m_values.getErrorValue();
    }
    return getReferenceFromInside(context, member);
}

/// Get the *required type* of the function of `requirement` for the conformance
/// `conformance`: the type that a member of the conforming type must have in order to
/// satisfy the requirement.
///
/// `requirement` must be a function of the interface of the conformance that the
/// checker judges. The result has an error when the type of the requirement has one,
/// and when it mentions an associated type that the struct of the conformance does
/// not satisfy. A diagnostic has reported each of those.
///
const Value* Checker::getRequiredTypeOfFunctionRequirement(
    const CheckContext& context,
    const StatedConformance& conformance,
    const DeclBinding* requirement)
{
    // The function type of the requirement is stated in terms of the parameters of
    // the interface, and the required type is that type at the arguments that the
    // proposition gives those parameters. The conformance itself is the argument of
    // the self witness parameter of the interface, so an associated type in the type
    // of the requirement becomes the type with which the struct satisfies it.
    //
    SLANG_ASSERT(isFunctionThatCheckerJudges(requirement));
    const Value* typeOfRequirement =
        requireFact(context.run, Analysis::Signature, requirement).value;
    return substituteArgumentsOfWitness(
        context,
        typeOfRequirement,
        getReferenceFromInside(context, conformance.binding),
        conformance.proposition);
}

/// Does the member of `member` satisfy the function of `requirement` for the
/// conformance `conformance`?
///
/// `member` must be a member of the struct of the conformance that has the name of
/// the requirement. `requirement` must be a function of the interface of the
/// conformance that the checker judges.
///
bool Checker::doesMemberSatisfyFunctionRequirement(
    const CheckContext& context,
    const DeclBinding* member,
    const StatedConformance& conformance,
    const DeclBinding* requirement)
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
    const Value* requiredType =
        getRequiredTypeOfFunctionRequirement(context, conformance, requirement);
    if (doesTypeHaveError(requiredType))
        return false;
    return requireFact(context.run, Analysis::Signature, member).value == requiredType;
}

/// Find the member that satisfies the function of `requirement` for the conformance
/// `conformance`, among the members of the scope of `context`, which must be the
/// member scope of the struct of the conformance.
///
/// `requirement` must be a function of the interface of the conformance that the
/// checker judges. Returns null when no member satisfies it.
///
const DeclBinding* Checker::findMemberThatSatisfiesFunctionRequirement(
    const CheckContext& context,
    const StatedConformance& conformance,
    const DeclBinding* requirement)
{
    for (const DeclBinding* member : findBindingsWithName(*context.scope, requirement->name))
    {
        if (doesMemberSatisfyFunctionRequirement(context, member, conformance, requirement))
            return member;
    }
    return nullptr;
}

/// Does the struct of the conformance of `conformance` lack a member for a
/// requirement that has the name of `requirement` and that stands before
/// `requirement` in their interface?
///
bool Checker::doesEarlierRequirementOfNameLackMember(
    const CheckContext& context,
    const DeclBinding* conformance,
    const DeclBinding* requirement)
{
    // The fact of `Satisfaction` about a requirement with a name is the error value
    // when no member satisfies the requirement. This function asks only for facts
    // about requirements that stand before `requirement`, so its requests form no
    // cycle among themselves. A fact can still depend on itself in another way, which
    // `requireFact` reports.
    //
    for (const DeclBinding* other : getRequirementsOfInterface(requirement->scope->owner))
    {
        if (other == requirement)
            return false;
        if (other->name != requirement->name)
            continue;
        const Value* satisfier = requireSatisfaction(context, conformance, other);
        if (isValueOfClass(satisfier, ValueClass::ErrorValue))
            return true;
    }
    SLANG_UNREACHABLE("a requirement is not among the requirements of its interface");
}

/// Does the member of `member` satisfy one of the functions among `requirements` that
/// the checker judges, for the conformance `conformance`?
///
/// `member` must be a member of the struct of the conformance, and `requirements`
/// must be requirements of the interface of the conformance that have the name of the
/// member.
///
bool Checker::doesMemberSatisfyAnyFunctionRequirement(
    const CheckContext& context,
    const DeclBinding* member,
    const StatedConformance& conformance,
    ConstArrayView<const DeclBinding*> requirements)
{
    for (const DeclBinding* requirement : requirements)
    {
        if (!isFunctionThatCheckerJudges(requirement))
            continue;
        if (doesMemberSatisfyFunctionRequirement(context, member, conformance, requirement))
            return true;
    }
    return false;
}

/// Report that no member satisfies the function of `requirement` for the conformance
/// `conformance`, unless a diagnostic already covers the mistake. The scope of
/// `context` must be the member scope of the struct of the conformance.
///
/// `requirement` must be a function of the interface of the conformance that has a
/// name, that the checker judges, and whose required type has no error.
///
void Checker::reportFunctionRequirementWithoutMember(
    const CheckContext& context,
    const StatedConformance& conformance,
    const DeclBinding* requirement)
{
    // Several requirements of an interface can have one name, as overloaded functions
    // do, and a struct that lacks a member for one of them usually lacks the others
    // for the same reason. One report therefore stands for all the requirements of a
    // name: the first of them that no member satisfies gets it.
    //
    if (doesEarlierRequirementOfNameLackMember(context, conformance.binding, requirement))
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
    if (doesFunctionRequirementHaveBody(requirement))
    {
        StringBuilder construct;
        construct << "a conformance that uses the body of the function '" << requirement->name
                  << "' of an interface";
        diagnoseNotSupportedYet(
            context,
            construct.produceString(),
            getRangeOfConformance(conformance));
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
        const bool doesMemberSatisfyRequirementOfName = doesMemberSatisfyAnyFunctionRequirement(
            context,
            member,
            conformance,
            requirementsWithName);
        if (doesMemberSatisfyRequirementOfName)
            continue;
        reportMemberThatDoesNotMatchRequirement(context, member, requirement->name);
        return;
    }

    // Every member with the name satisfies another requirement, or the struct has no
    // member with the name. No member is then at fault, and the report points at the
    // base that states the conformance.
    //
    reportStructWithoutMemberForRequirement(context, conformance, requirement->name);
}

//
// ## Witnesses
//

const Value* Checker::getPropositionOfWitnessParam(
    const CheckContext& context,
    const DeclBinding* binding)
{
    // A witness for the self witness parameter of an interface proves that the
    // conforming type of the interface conforms to the interface, at the generic
    // parameters of a generic interface. No term states that proposition.
    //
    const DeclContent* owner = binding->scope->owner;
    if (isSelfWitnessParam(binding))
    {
        const Value* interfaceReference = getSelfReference(context, owner->binding);
        const Value* conformingType =
            getReferenceFromInside(context, getConformingTypeParamOfInterface(owner));
        return m_values.getConformanceProposition(interfaceReference, conformingType);
    }

    if (isWitnessParamOfWhereClause(binding))
        return getPropositionOfWhereClause(context, binding);

    // The parser has reported a constraint that lacks its term.
    //
    auto clause = as<CSTTypeAscriptionClause>(binding->syntaxNode);
    SLANG_ASSERT(clause);
    const CSTTerm* term = getTypeTermOrNull(clause);
    if (!term)
        return m_values.getErrorValue();
    const Value* interfaceOfConstraint = evaluateInterfaceOfConstraintOrBase(context, term);
    if (isValueOfClass(interfaceOfConstraint, ValueClass::ErrorValue))
        return m_values.getErrorValue();
    const Value* constrainedType =
        getReferenceFromInside(context, getTypeParamOfWitnessParam(binding));
    return m_values.getConformanceProposition(interfaceOfConstraint, constrainedType);
}

//
// The *depth* of a generic type parameter is 0, and the depth of an associated type
// through an abstract witness is one more than the depth of the conforming type of
// that witness: with `T : I` and `associatedtype A : J` in `I`, the depth of `T.A` is
// 1, and that of an associated type `T.A.B` of `J` is 2.
//
// The source text names a type of the depth `n` as a name with `n` member accesses
// when the name is that of the type parameter and each member access names an
// associated type. We say that a term of that form has the depth `n` as well.
//

/// Get the depth of `term`, when `term` is a name or a chain of member accesses on a
/// name, none of them with generic arguments, as `T` and `T.A.B` are. Returns -1 for
/// a term of any other form.
///
static Index findDepthOfTerm(const CSTTerm* term)
{
    Index depth = 0;
    for (;;)
    {
        if (auto nameTerm = as<CSTNameTerm>(term))
        {
            if (nameTerm->genericArguments)
                return -1;
            return depth;
        }
        auto memberTerm = as<CSTMemberTerm>(term);
        if (!memberTerm)
            return -1;
        if (memberTerm->genericArguments)
            return -1;
        depth++;
        term = memberTerm->base;
    }
}

/// Get the depth of the subject of the `where` clause of the witness parameter
/// `witnessParam`, as `findDepthOfTerm` gives it.
///
static Index findDepthOfSubjectOfWhereClause(const DeclBinding* witnessParam)
{
    auto whereClause = as<CSTWhereClause>(witnessParam->syntaxNode);
    SLANG_ASSERT(whereClause);
    auto proposition = as<CSTConformanceProposition>(whereClause->proposition);
    SLANG_ASSERT(proposition);
    return findDepthOfTerm(proposition->subject);
}

/// Get the depth of the conforming type of the proposition of the abstract witness
/// `witness`.
///
static Index getDepthOfConformingTypeOfAbstractWitness(const Value* witness)
{
    // A conformance requirement through a witness is about the conforming type of
    // that witness, for a base of an interface, or about an associated type of that
    // conforming type, for a base of an associated type.
    //
    Index depth = 0;
    while (witness->valueClass == ValueClass::DynamicMemberRef)
    {
        if (!isConformanceRequirementOfBaseOfInterface(getBindingOfPath(witness)))
            depth++;
        witness = getBaseOfPath(witness);
    }

    // The root of the witness is a witness parameter. That of a `where` clause is
    // about the type that the subject of the clause names. A value names such a
    // witness parameter only when the proposition of the clause has no error, and
    // `getPropositionOfWhereClause` then makes sure that the term of the subject has
    // the depth of that type.
    //
    const DeclBinding* witnessParam = getBindingOfPath(witness);
    SLANG_ASSERT(witnessParam->content->contentClass == DeclContentClass::WitnessParam);
    if (isWitnessParamOfWhereClause(witnessParam))
    {
        const Index depthOfSubject = findDepthOfSubjectOfWhereClause(witnessParam);
        SLANG_ASSERT(depthOfSubject >= 0);
        return depth + depthOfSubject;
    }

    // Any other witness parameter is about a type parameter or about the conforming
    // type of an interface, which stands where a type parameter does.
    //
    return depth;
}

/// Get the depth of `type`, when `type` is a generic type parameter or an associated
/// type through an abstract witness. Returns -1 for any other type.
///
static Index findDepthOfTypeParameterOrAssociatedType(const Value* type)
{
    switch (type->valueClass)
    {
    case ValueClass::DirectDeclRef:
        if (getBindingOfPath(type)->content->contentClass != DeclContentClass::GenericTypeParam)
            return -1;
        return 0;

    // A requirement through a witness that names a conformance of a struct is what
    // the struct provides, so a `DynamicMemberRef` in normal form has an abstract
    // witness.
    //
    case ValueClass::DynamicMemberRef:
        if (getBindingOfPath(type)->content->contentClass != DeclContentClass::AssociatedType)
            return -1;
        return 1 + getDepthOfConformingTypeOfAbstractWitness(getBaseOfPath(type));

    default:
        return -1;
    }
}

/// Get the proposition that the `where` clause of the witness parameter of `binding`
/// states: that the type which the subject of the clause names conforms to the
/// interface that the clause names.
///
/// Returns the error value, after a report, when the subject names no type or is a
/// subject that the checker does not support yet, and when the clause names no
/// interface. Returns the error value without a report when a diagnostic has already
/// reported a term of the clause.
///
const Value* Checker::getPropositionOfWhereClause(
    const CheckContext& context,
    const DeclBinding* binding)
{
    auto whereClause = as<CSTWhereClause>(binding->syntaxNode);
    SLANG_ASSERT(whereClause);
    auto proposition = as<CSTConformanceProposition>(whereClause->proposition);
    SLANG_ASSERT(proposition);
    const Value* conformingType = checkTypeTerm(context, proposition->subject);
    if (isValueOfClass(conformingType, ValueClass::ErrorValue))
        return m_values.getErrorValue();

    // We read a clause about a generic type parameter or about an associated type,
    // whose subject names that type as a term of the depth of the type. A clause
    // about a struct, or about another type that a declaration states, would need a
    // rule for which witness of the type a term means: the conformance that the type
    // states, or the witness parameter of the clause. And
    // `appendWitnessParamsOfWhereClauses` tells from the depth of the subject which
    // types a clause could be about, which a subject that names its type in another
    // way, as through a type alias, would defeat.
    //
    const Index depthOfConformingType = findDepthOfTypeParameterOrAssociatedType(conformingType);
    const bool doesSubjectHaveDepthOfType =
        depthOfConformingType == findDepthOfSubjectOfWhereClause(binding);
    if (depthOfConformingType < 0 || !doesSubjectHaveDepthOfType)
    {
        diagnoseNotSupportedYet(
            context,
            "a `where` clause whose subject is neither the name of a generic type parameter "
            "nor a member access that names an associated type",
            getRangeOfNode(*context.tree, proposition->subject));
        return m_values.getErrorValue();
    }

    // The term of the interface can name a member of the conforming type, as that of
    // `where T : I<T.A>` does. The lookup of such a member asks which `where` clauses
    // are about the type while the proposition of this clause is not known yet, so
    // we record the conforming type for it. The lookup then finds this clause as a
    // witness whose proposition is being computed.
    //
    m_conformingTypesOfWhereClausesInProgress.add({binding, conformingType});
    const Value* interfaceOfConstraint =
        evaluateInterfaceOfConstraintOrBase(context, proposition->type);
    m_conformingTypesOfWhereClausesInProgress.removeLast();
    if (isValueOfClass(interfaceOfConstraint, ValueClass::ErrorValue))
        return m_values.getErrorValue();
    return m_values.getConformanceProposition(interfaceOfConstraint, conformingType);
}

const Value* Checker::getPropositionOfConformanceRequirement(
    const CheckContext& context,
    const DeclBinding* binding)
{
    const CSTTerm* term = static_cast<const CSTTerm*>(binding->syntaxNode);
    const Value* interfaceOfBase = evaluateInterfaceOfConstraintOrBase(context, term);
    if (isValueOfClass(interfaceOfBase, ValueClass::ErrorValue))
        return m_values.getErrorValue();

    // A base of the interface states that the conforming type conforms to the
    // interface of the base.
    //
    const DeclContent* interfaceContent = binding->scope->owner;
    if (isConformanceRequirementOfBaseOfInterface(binding))
    {
        // An interface cannot be a base of itself, directly or by way of other
        // interfaces. We ask for the proposition of each base of the interface of
        // this base, which asks for those of its own bases in turn, so that the
        // request for a proposition that needs itself reports such a cycle. The
        // propositions themselves say nothing that this one needs.
        //
        const DeclContent* contentOfBase = getContentOfPath(interfaceOfBase);
        for (const DeclBinding* baseOfBase :
             getConformanceRequirementsOfBasesOfInterface(contentOfBase))
            requireFact(context.run, Analysis::Signature, baseOfBase);
        const Value* conformingType =
            getReferenceFromInside(context, getConformingTypeParamOfInterface(interfaceContent));
        return m_values.getConformanceProposition(interfaceOfBase, conformingType);
    }

    // A base of an associated type states that the type which satisfies the
    // associated type conforms to the interface of the base. A declaration of the
    // interface names that type as the associated type through the self witness of
    // the interface.
    //
    const DeclBinding* selfWitnessParam = getSelfWitnessParamOfInterface(interfaceContent);
    const Value* associatedType = m_values.getDynamicMemberRef(
        getReferenceFromInside(context, selfWitnessParam),
        getAssociatedTypeOfConformanceRequirement(binding));
    return m_values.getConformanceProposition(interfaceOfBase, associatedType);
}

/// Get the reference to the interface that `term` names. `term` is the term of the
/// interface of a constraint, or the term of a base of an interface or of an
/// associated type.
///
/// Returns the error value, after a report, when the term names no interface.
/// Returns the error value without a report when a diagnostic has already reported
/// the term.
///
const Value* Checker::evaluateInterfaceOfConstraintOrBase(
    const CheckContext& context,
    const CSTTerm* term)
{
    const Value* value = evaluateStaticTerm(context, term);
    if (isValueOfClass(value, ValueClass::ErrorValue))
        return m_values.getErrorValue();

    // A constraint names an interface, and so does a base of an interface or of an
    // associated type, as a base of a struct does. A generic interface is an
    // interface only at its generic arguments.
    //
    const SourceRange rangeOfTerm = getRangeOfNode(*context.tree, term);
    if (!isReferenceToInterface(value))
    {
        StringBuilder textOfValue;
        appendValue(textOfValue, value);
        diagnose(
            context,
            Diagnostics::InvalidTypeForConstraint{
                .type = textOfValue.produceString(),
                .typeExp = rangeOfTerm});
        return m_values.getErrorValue();
    }

    return value;
}

/// Find the self witness parameter of the interface whose conforming type `type` is.
/// Returns null when `type` is not the conforming type of an interface.
///
static const DeclBinding* findSelfWitnessParamOfConformingType(const Value* type)
{
    if (type->valueClass != ValueClass::DirectDeclRef)
        return nullptr;
    const DeclBinding* conformingTypeParam = getBindingOfPath(type);
    if (conformingTypeParam->content->contentClass != DeclContentClass::ConformingTypeParam)
        return nullptr;
    return getSelfWitnessParamOfInterface(conformingTypeParam->scope->owner);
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

/// Is the `where` clause of the witness parameter `witnessParam` about the type
/// `type`, or could it be? `type` must be a generic type parameter or an associated
/// type, and the subject of the clause must have the depth of `type`.
///
/// A clause whose proposition is the error value could be about any such type, and
/// a diagnostic has reported it. A clause whose proposition is being computed could
/// be about `type` when its subject names `type`, and also when its subject is still
/// being evaluated.
///
bool Checker::couldWhereClauseBeAboutType(
    const CheckContext& context,
    const DeclBinding* witnessParam,
    const Value* type)
{
    AnalysisKey key;
    key.analysis = Analysis::Signature;
    key.binding = witnessParam;
    if (m_compileScope.analyses.getStateOfEntry(key) == AnalysisEntryState::Running)
    {
        for (const ConformingTypeOfWhereClause& entry : m_conformingTypesOfWhereClausesInProgress)
        {
            if (entry.witnessParam == witnessParam)
                return entry.conformingType == type;
        }

        // The subject of the clause is still being evaluated. That evaluation asks
        // only about types of a smaller depth, so the term of the interface of
        // another clause, whose proposition the evaluation needs, has asked about a
        // type that the subject could name. The proposition of this clause could
        // then depend on itself. The caller passes over a witness whose proposition
        // is being computed, and asks for that proposition, which reports the cycle,
        // when nothing else answers its question.
        //
        return true;
    }

    const Value* proposition = requireFact(context.run, Analysis::Signature, witnessParam).value;
    if (isValueOfClass(proposition, ValueClass::ErrorValue))
        return true;
    return getConformingTypeOfConformanceProposition(proposition) == type;
}

/// Append to `outWitnesses` the reference to the witness parameter of each `where`
/// clause that is about the type `type` or could be about it, among the `where`
/// clauses of the declarations around the scope of `context`.
///
/// Appends nothing for a type that is neither a generic type parameter nor an
/// associated type.
///
void Checker::appendWitnessParamsOfWhereClauses(
    const CheckContext& context,
    const Value* type,
    List<const Value*>& outWitnesses)
{
    // A clause whose proposition has no error is about a type parameter or about an
    // associated type, and the term of its subject has the depth of that type.
    //
    const Index depthOfType = findDepthOfTypeParameterOrAssociatedType(type);
    if (depthOfType < 0)
        return;

    // The code of a declaration, and of each declaration that it holds, can rely on
    // what the `where` clauses of the declaration state. The witness parameters of
    // those clauses stand in the parameter scope of the generic content of the
    // declaration, which is one of the scopes around the code.
    //
    for (const Scope* scope = context.scope; scope; scope = scope->parent)
    {
        if (scope->owner->contentClass != DeclContentClass::Generic)
            continue;
        for (const DeclBinding* parameter : scope->bindings)
        {
            if (!isWitnessParamOfWhereClause(parameter))
                continue;

            // We ask for the proposition of a clause only when its subject has the
            // depth of `type`. The subject of a clause can name an associated type
            // that another clause gives its type, as the subject of
            // `where C.Element : I` needs `where C : Container`, so the evaluation
            // of a subject asks which clauses are about a type of a smaller depth.
            // If that question computed the proposition of every clause, it would
            // compute that of a clause about a type of a greater depth, which in
            // turn needs the subject that is being evaluated.
            //
            if (findDepthOfSubjectOfWhereClause(parameter) != depthOfType)
                continue;
            if (!couldWhereClauseBeAboutType(context, parameter, type))
                continue;
            outWitnesses.add(getReferenceFromInside(context, parameter));
        }
    }
}

/// Append to `outWitnesses` each abstract witness that the type `type` conforms to an
/// interface, for code that looks up its names from the scope of `context`:
///
/// - For a generic type parameter, the reference to the witness parameter of the
///   constraint that the type parameter states after its name.
/// - For an associated type through an abstract witness, the reference to each
///   conformance requirement of the associated type through that same witness.
/// - For either, the reference to the witness parameter of each `where` clause that
///   `appendWitnessParamsOfWhereClauses` gives.
/// - For the conforming type of an interface, the self witness of the interface.
/// - For each of those witnesses, the witnesses that
///   `appendWitnessesOfBasesOfInterfaces` gives.
///
/// Appends nothing for any other type.
///
void Checker::appendAbstractWitnessesOfType(
    const CheckContext& context,
    const Value* type,
    List<const Value*>& outWitnesses)
{
    const Index indexOfFirstWitness = outWitnesses.getCount();

    // An associated type through an abstract witness conforms to the interface of
    // each conformance requirement that its declaration states, and the reference to
    // such a requirement through the same witness is the witness of that.
    //
    if (type->valueClass == ValueClass::DynamicMemberRef)
    {
        const Value* witnessOfInterface = getBaseOfPath(type);
        const DeclBinding* associatedType = getBindingOfPath(type);
        SLANG_ASSERT(associatedType->content->contentClass == DeclContentClass::AssociatedType);
        for (const DeclBinding* requirement :
             getConformanceRequirementsOfAssociatedType(associatedType))
        {
            outWitnesses.add(m_values.getDynamicMemberRef(witnessOfInterface, requirement));
        }
    }

    // A generic type parameter conforms to the interface of the constraint that it
    // states after its name.
    //
    if (const Value* witness = findWitnessOfTypeParameter(context, type))
        outWitnesses.add(witness);

    // A `where` clause states a conformance of a type as well, for the code of its
    // declaration.
    //
    appendWitnessParamsOfWhereClauses(context, type, outWitnesses);

    // The conforming type of an interface conforms to the interface, and the self
    // witness of the interface is the witness of that. Only the code of the
    // interface can name the conforming type, and the self witness parameter is in
    // scope there.
    //
    if (const DeclBinding* selfWitnessParam = findSelfWitnessParamOfConformingType(type))
        outWitnesses.add(getReferenceFromInside(context, selfWitnessParam));

    // A type that conforms to an interface conforms to each base of that interface.
    //
    appendWitnessesOfBasesOfInterfaces(context, indexOfFirstWitness, outWitnesses);
}

/// Append to `outWitnesses`, for each abstract witness that the list holds from
/// `indexOfFirstWitness` on, the witnesses that the conforming type of that witness
/// conforms to the bases of its interface, and to the bases of those in turn: the
/// reference to the conformance requirement of each base, through the witness.
///
/// Leaves out a witness that proves a proposition which a witness of the list from
/// `indexOfFirstWitness` on proves already.
///
void Checker::appendWitnessesOfBasesOfInterfaces(
    const CheckContext& context,
    Index indexOfFirstWitness,
    List<const Value*>& outWitnesses)
{
    // Two witnesses can lead to one base: with `interface J : I` and
    // `interface K : I`, a type that conforms to `J` and to `K` conforms to `I` by
    // way of either. The requirements of `I` through the two are the same members,
    // so we keep the first witness of each proposition. That also ends the walk
    // over interfaces that are bases of one another, which a diagnostic reports.
    //
    // We hold the proposition of each witness of the list from `indexOfFirstWitness`
    // on, or null for a witness whose bases we do not add: one whose proposition is
    // being computed, which the caller passes over, and one whose proposition is
    // the error value.
    //
    List<const Value*> propositions;
    for (Index i = indexOfFirstWitness; i < outWitnesses.getCount(); i++)
        propositions.add(findPropositionOfWitnessWithBases(context, outWitnesses[i]));

    // The list grows while we walk it, so the walk reaches the bases of each base.
    //
    for (Index i = indexOfFirstWitness; i < outWitnesses.getCount(); i++)
    {
        const Value* proposition = propositions[i - indexOfFirstWitness];
        if (!proposition)
            continue;
        const Value* witness = outWitnesses[i];
        const DeclContent* interfaceContent =
            getContentOfPath(getInterfaceOfConformanceProposition(proposition));
        for (const DeclBinding* requirement :
             getConformanceRequirementsOfBasesOfInterface(interfaceContent))
        {
            const Value* witnessOfBase = m_values.getDynamicMemberRef(witness, requirement);
            const Value* propositionOfBase =
                findPropositionOfWitnessWithBases(context, witnessOfBase);
            if (propositionOfBase && propositions.contains(propositionOfBase))
                continue;
            outWitnesses.add(witnessOfBase);
            propositions.add(propositionOfBase);
        }
    }
}

/// Get the proposition of the abstract witness `witness`, or null when the
/// proposition is being computed or is the error value.
///
const Value* Checker::findPropositionOfWitnessWithBases(
    const CheckContext& context,
    const Value* witness)
{
    if (isPropositionOfWitnessBeingComputed(witness))
        return nullptr;
    const Value* proposition = getPropositionOfWitness(context, witness);
    if (!isValueOfClass(proposition, ValueClass::ConformanceProposition))
        return nullptr;
    return proposition;
}

/// Append to `outWitnesses` each witness that the type `type` conforms to an
/// interface: the abstract witnesses of a generic type parameter and of an associated
/// type, as `appendAbstractWitnessesOfType` gives them, and the reference to each
/// conformance of a struct.
///
/// Appends nothing for any other type.
///
void Checker::appendWitnessesOfType(
    const CheckContext& context,
    const Value* type,
    List<const Value*>& outWitnesses)
{
    appendAbstractWitnessesOfType(context, type, outWitnesses);

    // A struct conforms to the interface of each of its conformances, which are
    // members of the struct.
    //
    if (!isValueOfClass(type, ValueClass::Path))
        return;
    const DeclContent* contentOfType = getContentOfPath(type);
    if (contentOfType->contentClass != DeclContentClass::Struct)
        return;
    for (const DeclBinding* member : contentOfType->memberScope->bindings)
    {
        if (member->content->contentClass != DeclContentClass::Conformance)
            continue;
        outWitnesses.add(m_values.getStaticMemberRef(type, member));
    }
}

/// Is the analysis that computes the proposition of the witness `witness` running?
///
bool Checker::isPropositionOfWitnessBeingComputed(const Value* witness)
{
    // The fact of `Signature` states the proposition of an abstract witness, and the
    // fact of `ConformanceTarget` states the proposition of a conformance, as
    // `getPropositionOfWitness` reads them.
    //
    AnalysisKey key;
    key.analysis = isAbstractWitness(witness) ? Analysis::Signature : Analysis::ConformanceTarget;
    key.binding = getBindingOfPath(witness);
    return m_compileScope.analyses.getStateOfEntry(key) == AnalysisEntryState::Running;
}

MembersThroughWitness Checker::findMembersThroughWitnesses(
    const CheckContext& context,
    const Value* type,
    UnownedStringSlice name)
{
    // A type has, through each of its abstract witnesses, the requirements of the
    // interface of that witness.
    //
    List<const Value*> witnesses;
    appendAbstractWitnessesOfType(context, type, witnesses);
    MembersThroughWitness result;
    bool hasWitnessWithError = false;
    const Value* witnessBeingComputed = nullptr;
    for (const Value* witness : witnesses)
    {
        // The lookup can run while the analysis of one of these witnesses does: a
        // base of an associated type can name a member of the associated type
        // itself, as the base `J<A.B>` of `associatedtype A : J<A.B>, K` does. The
        // interface of that base is not known yet, so we look at the other witnesses
        // before we ask for it.
        //
        if (isPropositionOfWitnessBeingComputed(witness))
        {
            if (!witnessBeingComputed)
                witnessBeingComputed = witness;
            continue;
        }

        // A witness whose proposition has an error gives no scope, and a diagnostic
        // has reported it.
        //
        const Scope* requirements = getScopeOfRequirementsOfWitness(context, witness);
        if (!requirements)
        {
            hasWitnessWithError = true;
            continue;
        }
        const ConstArrayView<const DeclBinding*> members =
            findBindingsWithName(*requirements, name);
        if (members.getCount() == 0)
            continue;

        // The interfaces of two witnesses can each require a member of the name.
        // The members of both are then what the name finds, and we do not gather
        // members through more than one witness yet.
        //
        if (result.kind == MembersThroughWitness::Kind::Found)
        {
            result.kind = MembersThroughWitness::Kind::RequiredThroughTwoWitnesses;
            return result;
        }
        result.kind = MembersThroughWitness::Kind::Found;
        result.witness = witness;
        result.members = members;
    }
    if (result.kind != MembersThroughWitness::Kind::None)
        return result;

    // A witness with an error could be the one whose interface requires the member.
    //
    if (hasWitnessWithError)
    {
        result.kind = MembersThroughWitness::Kind::BlockedByError;
        return result;
    }

    // No other witness gives a member of the name, so only the witness whose
    // proposition is being computed could. That proposition then depends on itself,
    // and the request for it reports the cycle.
    //
    if (witnessBeingComputed)
    {
        getPropositionOfWitness(context, witnessBeingComputed);
        result.kind = MembersThroughWitness::Kind::BlockedByError;
    }
    return result;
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
    // fact of `Signature` about a witness parameter or about a conformance
    // requirement states it, and so does the fact of `ConformanceTarget` about a
    // conformance, each in terms of the parameters that its declaration can name.
    //
    const DeclBinding* binding = getBindingOfPath(witness);
    if (isAbstractWitness(witness))
        return getTypeOfReference(context, witness);

    SLANG_ASSERT(binding->content->contentClass == DeclContentClass::Conformance);
    const Value* proposition = requireFact(context.run, Analysis::ConformanceTarget, binding).value;
    return substituteArgumentsOfPath(context, proposition, witness);
}

const Value* Checker::substituteArgumentsOfPath(
    const CheckContext& context,
    const Value* value,
    const Value* path)
{
    RequirementReducerOfChecker reducer(*this, context);
    return m_values.substituteArgumentsOfPath(value, path, reducer);
}

const Value* Checker::substituteArgumentsOfWitness(
    const CheckContext& context,
    const Value* value,
    const Value* witness,
    const Value* proposition)
{
    RequirementReducerOfChecker reducer(*this, context);
    return m_values.substituteArgumentsOfWitness(value, witness, proposition, reducer);
}

const Value* Checker::getRequirementThroughConformance(
    const CheckContext& context,
    const Value* conformance,
    const DeclBinding* requirement)
{
    // The fact of `Satisfaction` states what the struct provides in terms of the
    // generic parameters that the struct can name, and the path to the conformance
    // gives those parameters their arguments.
    //
    const Value* satisfier =
        requireSatisfaction(context, getBindingOfPath(conformance), requirement);

    // What the struct provides can name a requirement through another conformance,
    // and the substitution then begins the reduction of that one before this one
    // ends. The reductions in progress are therefore a chain in which each needs the
    // next, and `beginReduction` refuses one that would make the chain endless.
    //
    const Reduction reduction{conformance, requirement};
    if (!beginReduction(context, reduction))
        return m_values.getErrorValue();
    const Value* requirementThroughConformance =
        substituteArgumentsOfPath(context, satisfier, conformance);
    m_reductionsInProgress.removeLast();
    return requirementThroughConformance;
}

/// Add `reduction` to the reductions in progress, unless the reduction has no result.
///
/// Returns false, and adds nothing, for a reduction without a result: one that a
/// reduction in progress is, and one that would make more than
/// `kMaxCountOfReductionsInProgress` reductions be in progress. The first request for
/// such a reduction reports it.
///
bool Checker::beginReduction(const CheckContext& context, const Reduction& reduction)
{
    // Several terms can ask for one reduction, and one report says everything about
    // it.
    //
    if (m_reductionsWithoutResult.contains(reduction))
        return false;

    // Nothing in the language keeps a reduction from needing itself. With
    //
    //     interface I { associatedtype A : I; }
    //     struct P<T : I> : I { typealias A = T.A.A; }
    //     struct S : I { typealias A = P<S>; }
    //
    // the type `P<S>.A` is `S.A.A`, and `S.A` is `P<S>`, so `P<S>.A` is `P<S>.A`. No
    // type is the result of such a reduction.
    //
    const Index indexOfSameReduction = m_reductionsInProgress.indexOf(reduction);
    if (indexOfSameReduction != -1)
    {
        reportReductionThatNeedsItself(context, indexOfSameReduction);
        m_reductionsWithoutResult.add(reduction);
        return false;
    }

    // A chain of reductions can also go on without one of them coming up again:
    // with `struct S<X> : I { typealias A = P<S<S<X>>>; }` in place of `S` above,
    // each reduction needs one about a larger type. We cannot tell such a chain from
    // a long one that ends, so we follow a chain up to a fixed length, which also
    // bounds how deep the calls of the substitution nest.
    //
    if (m_reductionsInProgress.getCount() >= kMaxCountOfReductionsInProgress)
    {
        // The report is about the reduction that began the chain. The one that we
        // refuse here is about a type that few people could read.
        //
        const Reduction& firstReduction = m_reductionsInProgress[0];
        StringBuilder fact;
        appendDescriptionOfReduction(fact, firstReduction);
        diagnose(
            context,
            Diagnostics::ChainOfRequirementsThroughConformancesTooLong{
                .fact = fact.produceString(),
                .limit = String(int64_t(kMaxCountOfReductionsInProgress)),
                .decl = getRangeToReport(getBindingOfPath(firstReduction.conformance))});
        m_reductionsWithoutResult.add(reduction);
        return false;
    }

    m_reductionsInProgress.add(reduction);
    return true;
}

/// Report that the reduction in progress at `indexOfReduction` needs itself: the last
/// reduction in progress needs it.
///
void Checker::reportReductionThatNeedsItself(const CheckContext& context, Index indexOfReduction)
{
    const Reduction& reduction = m_reductionsInProgress[indexOfReduction];
    StringBuilder fact;
    appendDescriptionOfReduction(fact, reduction);
    Diagnostics::CyclicDependency diagnostic{
        .fact = fact.produceString(),
        .decl = getRangeToReport(getBindingOfPath(reduction.conformance))};

    // When the reduction is the last one in progress, it needs itself directly, and
    // the message of the diagnostic already says everything about the cycle.
    // Otherwise the notes walk the cycle: each reduction from this one on needs the
    // one after it, and the last needs this one.
    //
    const Index reductionCount = m_reductionsInProgress.getCount();
    if (indexOfReduction != reductionCount - 1)
    {
        for (Index i = indexOfReduction; i < reductionCount; i++)
        {
            const Reduction& dependent = m_reductionsInProgress[i];
            const Reduction& needed =
                i + 1 < reductionCount ? m_reductionsInProgress[i + 1] : reduction;

            StringBuilder dependentFact;
            appendDescriptionOfReduction(dependentFact, dependent);
            StringBuilder neededFact;
            appendDescriptionOfReduction(neededFact, needed);
            diagnostic.dependencies.add(Diagnostics::CyclicDependency::Dependency{
                .dependentFact = dependentFact.produceString(),
                .neededFact = neededFact.produceString(),
                .dependent = getRangeToReport(getBindingOfPath(dependent.conformance))});
        }
    }
    diagnose(context, diagnostic);
}

const Value* Checker::findWitness(const CheckContext& context, const Value* proposition)
{
    SLANG_ASSERT(isValueOfClass(proposition, ValueClass::ConformanceProposition));
    SLANG_ASSERT(isReferenceToInterface(getInterfaceOfConformanceProposition(proposition)));
    const Value* conformingType = getConformingTypeOfConformanceProposition(proposition);
    SLANG_ASSERT(!doesTypeHaveError(conformingType));

    // A type conforms to the interfaces that a statement which we read gives it,
    // and to no other: a struct to the interface of each of its conformances, a
    // generic type parameter or an associated type through an abstract witness to
    // the interface of each of its constraints and bases, and such a type also to
    // each base of an interface that it conforms to. Each of those statements has a
    // witness, and the witness of the proposition is the one whose proposition is
    // that very proposition. Two propositions are the same value when they state the
    // same thing, because the table of values holds one value for each structure.
    //
    List<const Value*> witnesses;
    appendWitnessesOfType(context, conformingType, witnesses);
    bool hasWitnessWithError = false;
    const Value* witnessBeingComputed = nullptr;
    for (const Value* witness : witnesses)
    {
        // The search can run while the analysis of one of these witnesses does: a
        // base can name a generic type that takes a witness about the very type
        // that states the base. The base `J<V<S>>` of `struct S : J<V<S>>, I` does so
        // for `struct V<T : I>`, and the base `J<V<A>>` of
        // `associatedtype A : J<V<A>>, I` does as well. The proposition of that base
        // is not known yet, so we look at the other witnesses before we ask for it.
        //
        if (isPropositionOfWitnessBeingComputed(witness))
        {
            if (!witnessBeingComputed)
                witnessBeingComputed = witness;
            continue;
        }

        const Value* propositionOfWitness = getPropositionOfWitness(context, witness);
        if (propositionOfWitness == proposition)
            return witness;
        if (isValueOfClass(propositionOfWitness, ValueClass::ErrorValue))
            hasWitnessWithError = true;
    }

    // A base or a constraint with an error could name the interface of the
    // proposition, and a diagnostic has reported it.
    //
    if (hasWitnessWithError)
        return m_values.getErrorValue();

    // No other witness is the witness of the proposition, so only the one whose
    // proposition is being computed could be. That proposition then depends on
    // itself, and the request for it reports the cycle.
    //
    if (witnessBeingComputed)
    {
        getPropositionOfWitness(context, witnessBeingComputed);
        return m_values.getErrorValue();
    }
    return nullptr;
}

/// Get the noun phrase with which a report names a statement of conformance that the
/// checker does not read yet and that could state `proposition`, a conformance
/// proposition whose operands have no error, for code that looks up its names from
/// the scope of `context`. Returns null when the code can reach no such statement.
///
/// The checker reads the bases of a struct, of an interface and of an associated
/// type, and the constraints of a generic declaration that have a witness parameter.
/// When `findWitness` finds no witness among those, the proposition can still hold
/// by a statement of another form, and the checker then cannot say that the
/// conforming type does not conform.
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
    // its declaration, and we read only the clauses that have a witness parameter.
    // Such a clause can only be about a type that it can name, and it cannot name a
    // generic type parameter of a declaration that it does not lie in, as the type
    // parameter of another candidate of a call is, or an associated type of such a
    // type parameter.
    //
    if (doesDeclarationAroundScopeStateWhereClauseWithoutWitnessParam(context.scope))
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
                substituteArgumentsOfPath(context, constraint, referenceSoFar);

            // An argument can make the constraint the error value: a constraint can
            // name an associated type of a type parameter, and the struct that is
            // the argument of that parameter can lack the associated type. A
            // diagnostic has reported that, and we cannot tell whether the
            // constraint holds.
            //
            if (isValueOfClass(proposition, ValueClass::ErrorValue))
            {
                specialization.kind = SpecializationOfGeneric::Kind::BlockedByError;
                return specialization;
            }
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

    // The constraint of a `where` clause is about a type that need not be a type
    // argument: with `where T.A : I`, it is the associated type `A` of the argument
    // for `T`. The report then names the declaration that states the clause.
    //
    const DeclBinding* witnessParam = unmetConstraint.witnessParam;
    if (isWitnessParamOfWhereClause(witnessParam))
    {
        StringBuilder textOfDeclaration;
        appendDescriptionOfDeclaration(textOfDeclaration, witnessParam->scope->owner->binding);
        diagnose(
            context,
            Diagnostics::TypeDoesNotConformAsWhereClauseRequires{
                .type = textOfType.produceString(),
                .interface = textOfInterface.produceString(),
                .decl = textOfDeclaration.produceString(),
                .location = range});
        return;
    }
    diagnose(
        context,
        Diagnostics::TypeArgumentForGenericParameterDoesNotConformToInterface{
            .typeArg = textOfType.produceString(),
            .param = getTypeParamOfWitnessParam(witnessParam)->name,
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

void Checker::reportRequirementThatCheckerDoesNotJudge(
    const CheckContext& context,
    SourceRange range)
{
    diagnoseNotSupportedYet(
        context,
        "a use, through a generic type parameter or an associated type, of a member of an "
        "interface that is neither a function without generic parameters nor an associated "
        "type without a `where` clause",
        range);
}

void Checker::reportRequirementNamedInExpressionInsideInterface(
    const CheckContext& context,
    SourceRange range)
{
    diagnoseNotSupportedYet(
        context,
        "a use of a member of an interface by its name in an expression inside the interface",
        range);
}

} // namespace SlangRemastered
