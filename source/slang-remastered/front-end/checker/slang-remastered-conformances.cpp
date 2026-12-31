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
// - `Satisfaction` computes what the struct provides for one requirement of that
//   interface: the function that satisfies a function, the type that satisfies an
//   associated type, or the witness that satisfies a conformance requirement.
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
// its type for the associated type conforms.
//
// A *witness* is a value that shows that a type conforms to an interface, and
// `hir.md` describes its forms. The reference to a conformance of a struct is one.
// The others are *abstract witnesses*: the reference to the *witness parameter* that
// collection creates for the constraint that a generic type parameter states after
// its name, and the reference to a conformance requirement through an abstract
// witness, which shows that an associated type conforms to the interface of its base.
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
        return !doesDeclarationStateWhereClause(requirement->syntaxNode);

    // A base of an associated type is a requirement of its own, which we judge
    // whatever its associated type states besides.
    //
    case DeclContentClass::ConformanceRequirement:
        return true;

    default:
        return false;
    }
}

namespace
{

/// Is `member` a declaration whose name is a type without generic arguments: a struct,
/// an enum or a type alias that has no generic parameters?
///
bool doesMemberNameTypeWithoutGenericArguments(const DeclBinding* member);

/// Find the first member of `scope`, the member scope of a struct, that has the name
/// `name` and that can satisfy an associated type: a struct, an enum or a type alias
/// without generic parameters. Returns null when the scope holds no such member.
///
const DeclBinding* findMemberThatNamesType(const Scope& scope, UnownedStringSlice name)
{
    for (const DeclBinding* member : findBindingsWithName(scope, name))
    {
        if (doesMemberNameTypeWithoutGenericArguments(member))
            return member;
    }
    return nullptr;
}

bool doesMemberNameTypeWithoutGenericArguments(const DeclBinding* member)
{
    // The binding of a generic declaration holds a generic content, so the class of
    // the content of the binding itself says that the declaration is not generic.
    //
    switch (member->content->contentClass)
    {
    case DeclContentClass::Struct:
    case DeclContentClass::Enum:
    case DeclContentClass::TypeAlias:
        return true;
    default:
        return false;
    }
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
                "a conformance to an interface with a requirement that is neither a function "
                "without generic parameters nor an associated type without a `where` clause",
                getRangeOfNode(*context.tree, conformance->syntaxNode));
        }
        return result;
    }

    // What satisfies a conformance requirement is a witness. The requirement has no
    // name, so this test stands before the one for a requirement that lacks its name.
    //
    if (requirement->content->contentClass == DeclContentClass::ConformanceRequirement)
    {
        result.value = findWitnessThatSatisfiesConformanceRequirement(
            context,
            conformance,
            requirement,
            proposition);
        return result;
    }

    // The parser has reported a requirement that lacks its name, and no member of the
    // struct has the name of such a requirement.
    //
    if (requirement->name.getLength() == 0)
        return result;

    // What satisfies an associated type is a type, and what satisfies a function is a
    // function of the struct.
    //
    if (requirement->content->contentClass == DeclContentClass::AssociatedType)
    {
        result.value =
            findTypeThatSatisfiesAssociatedType(context, conformance, requirement, proposition);
        return result;
    }

    // A diagnostic has reported a requirement whose type has an error. The required
    // type also has an error when it mentions an associated type that the struct does
    // not satisfy, which the fact about that associated type has reported.
    //
    const Value* requiredType =
        getRequiredTypeOfRequirement(context, conformance, requirement, proposition);
    if (doesTypeHaveError(requiredType))
        return result;

    const DeclBinding* member =
        findMemberThatSatisfiesRequirement(context, conformance, requirement, proposition);
    if (!member)
    {
        reportRequirementWithoutMember(context, conformance, requirement, proposition);
        return result;
    }
    result.value = getReferenceFromInside(context, member);
    return result;
}

/// Find the witness that satisfies the conformance requirement of `requirement` for
/// the conformance of `conformance`, which states `proposition`: a witness that the
/// type with which the struct satisfies the associated type of the requirement
/// conforms to the interface of the requirement. The scope of `context` must be the
/// member scope of the struct of the conformance.
///
/// `requirement` must be a conformance requirement of the interface of `proposition`.
///
/// Returns the error value, after a report, when that type has no such witness,
/// unless a diagnostic already covers the mistake. Returns the error value without a
/// report when a diagnostic has reported the base of the requirement, the associated
/// type of the struct, or something that could be why the search finds no witness.
///
const Value* Checker::findWitnessThatSatisfiesConformanceRequirement(
    const CheckContext& context,
    const DeclBinding* conformance,
    const DeclBinding* requirement,
    const Value* proposition)
{
    // The fact of `Signature` about the requirement is the proposition that its base
    // states about its associated type, in terms of the parameters of the interface.
    // What the struct has to show is that proposition at the conformance, in which
    // the type that satisfies the associated type stands for the associated type.
    //
    const Value* propositionOfRequirement =
        requireFact(context.run, Analysis::Signature, requirement).value;
    if (isValueOfClass(propositionOfRequirement, ValueClass::ErrorValue))
        return m_values.getErrorValue();
    const Value* requiredProposition = substituteArgumentsOfWitness(
        context,
        propositionOfRequirement,
        getReferenceFromInside(context, conformance),
        proposition);

    // The struct can lack the associated type, or another associated type that the
    // base names, and the fact about that associated type has then reported it.
    //
    if (doesTypeHaveError(getConformingTypeOfConformanceProposition(requiredProposition)))
        return m_values.getErrorValue();
    if (doesTypeHaveError(getInterfaceOfConformanceProposition(requiredProposition)))
        return m_values.getErrorValue();

    const Value* witness = findWitness(context, requiredProposition);
    if (witness)
        return witness;

    // An associated type can state several bases, and a type that conforms to none
    // of them is one mistake. One report therefore stands for all the conformance
    // requirements of an associated type: the first of them that lacks a witness
    // gets it.
    //
    if (doesEarlierConformanceRequirementLackWitness(context, conformance, requirement))
        return m_values.getErrorValue();

    // Without a witness, the type does not conform, unless a statement that we do
    // not read could be what makes it conform.
    //
    const SourceRange rangeOfBase = getRangeOfNode(*context.tree, conformance->syntaxNode);
    if (const char* construct = findUnreadStatementOfConformance(context, requiredProposition))
    {
        diagnoseNotSupportedYet(context, construct, rangeOfBase);
        return m_values.getErrorValue();
    }

    // The member of the struct that satisfies the associated type is what does not
    // meet the requirement.
    //
    const DeclBinding* associatedType = getAssociatedTypeOfConformanceRequirement(requirement);
    const DeclBinding* member = findMemberThatNamesType(*context.scope, associatedType->name);
    SLANG_ASSERT(member);
    diagnose(
        context,
        Diagnostics::MemberDoesNotMatchRequirementSignature{
            .member = getRangeToReport(member),
            .memberText = associatedType->name});
    return m_values.getErrorValue();
}

/// Find the type that satisfies the associated type of `requirement` for the
/// conformance of `conformance`, which states `proposition`: the type that a member of
/// the struct of the conformance with the name of the associated type declares or
/// names. The scope of `context` must be the member scope of that struct.
///
/// `requirement` must be an associated type of the interface of `proposition` that has
/// a name and that the checker judges.
///
/// Returns the error value, after a report, when no member of the struct is such a
/// type, unless a diagnostic already covers the mistake. Returns the error value
/// without a report when the member is a type alias whose type a diagnostic has
/// reported.
///
const Value* Checker::findTypeThatSatisfiesAssociatedType(
    const CheckContext& context,
    const DeclBinding* conformance,
    const DeclBinding* requirement,
    const Value* proposition)
{
    // The reference to a struct or to an enum is the type that it declares, and the
    // normal form of the reference to a type alias is the type that the alias names.
    // A generic declaration names a type only at generic arguments, and an associated
    // type takes none.
    //
    if (const DeclBinding* member = findMemberThatNamesType(*context.scope, requirement->name))
        return getReferenceFromInside(context, member);
    const ConstArrayView<const DeclBinding*> membersWithName =
        findBindingsWithName(*context.scope, requirement->name);

    // One report stands for all the requirements of a name, as it does for the
    // functions of an interface: the first of them that the struct does not satisfy
    // gets it.
    //
    if (doesEarlierRequirementOfNameLackMember(context, conformance, requirement))
        return m_values.getErrorValue();

    // A member with the name that is no such type is not what the associated type
    // asks for, so we point at the first of them.
    //
    if (membersWithName.getCount() != 0)
    {
        diagnose(
            context,
            Diagnostics::MemberDoesNotMatchRequirementSignature{
                .member = getRangeToReport(membersWithName[0]),
                .memberText = requirement->name});
        return m_values.getErrorValue();
    }

    // Without a member of the name, the struct lacks a member for the requirement.
    //
    StringBuilder textOfType;
    appendValue(textOfType, getConformingTypeOfConformanceProposition(proposition));
    diagnose(
        context,
        Diagnostics::TypeDoesntImplementInterfaceRequirement{
            .type = textOfType.produceString(),
            .member = requirement->name,
            .location = getRangeOfNode(*context.tree, conformance->syntaxNode)});
    return m_values.getErrorValue();
}

/// Get the *required type* of the requirement of `requirement` for the conformance of
/// `conformance`, which states `proposition`: the type that a member of the conforming
/// type must have in order to satisfy the requirement.
///
/// `requirement` must be a requirement of the interface of `proposition`, and a
/// function that the checker judges. The result has an error when the type of the
/// requirement has one, and when it mentions an associated type that the struct of the
/// conformance does not satisfy. A diagnostic has reported each of those.
///
const Value* Checker::getRequiredTypeOfRequirement(
    const CheckContext& context,
    const DeclBinding* conformance,
    const DeclBinding* requirement,
    const Value* proposition)
{
    // The function type of the requirement is stated in terms of the parameters of
    // the interface, and the required type is that type at the arguments that the
    // proposition gives those parameters. The conformance itself is the argument of
    // the self witness of the interface, so an associated type in the type of the
    // requirement becomes the type with which the struct satisfies it.
    //
    SLANG_ASSERT(isFunctionThatCheckerJudges(requirement));
    const Value* typeOfRequirement =
        requireFact(context.run, Analysis::Signature, requirement).value;
    return substituteArgumentsOfWitness(
        context,
        typeOfRequirement,
        getReferenceFromInside(context, conformance),
        proposition);
}

/// Does the member of `member` satisfy the requirement of `requirement` for the
/// conformance of `conformance`, which states `proposition`?
///
/// `member` must be a member of the struct of the conformance that has the name of
/// the requirement. `requirement` must be a requirement of the interface of
/// `proposition`, and a function that the checker judges.
///
bool Checker::doesMemberSatisfyRequirement(
    const CheckContext& context,
    const DeclBinding* member,
    const DeclBinding* conformance,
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
    const Value* requiredType =
        getRequiredTypeOfRequirement(context, conformance, requirement, proposition);
    if (doesTypeHaveError(requiredType))
        return false;
    return requireFact(context.run, Analysis::Signature, member).value == requiredType;
}

/// Find the member that satisfies the requirement of `requirement` for the conformance
/// of `conformance`, which states `proposition`, among the members of the scope of
/// `context`, which must be the member scope of the struct of the conformance.
///
/// `requirement` must be a requirement of the interface of `proposition`, and a
/// function that the checker judges. Returns null when no member satisfies it.
///
const DeclBinding* Checker::findMemberThatSatisfiesRequirement(
    const CheckContext& context,
    const DeclBinding* conformance,
    const DeclBinding* requirement,
    const Value* proposition)
{
    for (const DeclBinding* member : findBindingsWithName(*context.scope, requirement->name))
    {
        if (doesMemberSatisfyRequirement(context, member, conformance, requirement, proposition))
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
    // satisfies the requirement. The fact about a requirement asks, among the facts
    // about requirements of its name, only for those about requirements that stand
    // before it, so these requests form no cycle.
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

/// Does the conformance of `conformance` lack a witness for a conformance requirement
/// that has the associated type of `requirement` and that stands before `requirement`
/// in their interface?
///
/// `requirement` must be a conformance requirement.
///
bool Checker::doesEarlierConformanceRequirementLackWitness(
    const CheckContext& context,
    const DeclBinding* conformance,
    const DeclBinding* requirement)
{
    // The conformance requirements of an associated type stand right after it in
    // their interface, so those before `requirement` are the requirements between
    // the two. The fact of `Satisfaction` about a conformance requirement is the
    // error value when the conformance has no witness for it. The fact about a
    // conformance requirement asks, among the facts about conformance requirements,
    // only for those about requirements that stand before it, so these requests form
    // no cycle.
    //
    const DeclBinding* associatedType = getAssociatedTypeOfConformanceRequirement(requirement);
    bool isAfterAssociatedType = false;
    for (const DeclBinding* other : getRequirementsOfInterface(requirement->scope->owner))
    {
        if (other == requirement)
            return false;
        if (other == associatedType)
        {
            isAfterAssociatedType = true;
            continue;
        }
        if (!isAfterAssociatedType)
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

/// Does the member of `member` satisfy a function among `requirements` for the
/// conformance of `conformance`, which states `proposition`?
///
/// `member` must be a member of the struct of the conformance, and `requirements`
/// must be requirements of the interface of `proposition` that have the name of the
/// member.
///
bool Checker::doesMemberSatisfyAnyRequirement(
    const CheckContext& context,
    const DeclBinding* member,
    const DeclBinding* conformance,
    ConstArrayView<const DeclBinding*> requirements,
    const Value* proposition)
{
    for (const DeclBinding* requirement : requirements)
    {
        if (!isFunctionThatCheckerJudges(requirement))
            continue;
        if (doesMemberSatisfyRequirement(context, member, conformance, requirement, proposition))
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
/// name, that is a function that the checker judges, and whose required type has no
/// error.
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
        const bool doesMemberSatisfyRequirementOfName = doesMemberSatisfyAnyRequirement(
            context,
            member,
            conformance,
            requirementsWithName,
            proposition);
        if (doesMemberSatisfyRequirementOfName)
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
    // The self witness of an interface proves that the conforming type of the
    // interface conforms to the interface, at the generic parameters of a generic
    // interface. No term states that proposition.
    //
    const DeclContent* owner = binding->scope->owner;
    if (owner->contentClass == DeclContentClass::Interface)
    {
        const Value* interfaceReference = getSelfReference(context, owner->binding);
        const Value* conformingType =
            getReferenceFromInside(context, getConformingTypeParamOfInterface(owner));
        return m_values.getConformanceProposition(interfaceReference, conformingType);
    }

    // The parser has reported a constraint that lacks its term.
    //
    auto clause = as<CSTTypeAscriptionClause>(binding->syntaxNode);
    SLANG_ASSERT(clause);
    const CSTTerm* term = getTypeTermOrNull(clause);
    if (!term)
        return m_values.getErrorValue();
    const Value* constraint = evaluateInterfaceOfConstraint(context, term);
    if (isValueOfClass(constraint, ValueClass::ErrorValue))
        return m_values.getErrorValue();
    const Value* constrainedType =
        getReferenceFromInside(context, getTypeParamOfWitnessParam(binding));
    return m_values.getConformanceProposition(constraint, constrainedType);
}

const Value* Checker::getPropositionOfConformanceRequirement(
    const CheckContext& context,
    const DeclBinding* binding)
{
    // The base of an associated type states a constraint on the type that satisfies
    // the associated type. A declaration of the interface names that type as the
    // associated type through the self witness of the interface.
    //
    const CSTTerm* term = static_cast<const CSTTerm*>(binding->syntaxNode);
    const Value* constraint = evaluateInterfaceOfConstraint(context, term);
    if (isValueOfClass(constraint, ValueClass::ErrorValue))
        return m_values.getErrorValue();
    const DeclBinding* selfWitnessParam = getSelfWitnessParamOfInterface(binding->scope->owner);
    const Value* constrainedType = m_values.getDynamicMemberRef(
        getReferenceFromInside(context, selfWitnessParam),
        getAssociatedTypeOfConformanceRequirement(binding));
    return m_values.getConformanceProposition(constraint, constrainedType);
}

/// Get the reference to the interface that `term` names, the term of a constraint: of
/// the constraint that a generic type parameter states after its name, or of a base of
/// an associated type.
///
/// Returns the error value, after a report, when the term names no interface, or
/// names an interface that states bases, which the checker does not read yet. Returns
/// the error value without a report when a diagnostic has already reported the term.
///
const Value* Checker::evaluateInterfaceOfConstraint(
    const CheckContext& context,
    const CSTTerm* term)
{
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
    return constraint;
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

/// Append to `outWitnesses` each abstract witness that the type `type` conforms to an
/// interface: the witness parameter of the constraint of a generic type parameter,
/// and the reference to each conformance requirement of an associated type through
/// the witness through which `type` names that associated type.
///
/// Appends nothing for any other type, and nothing for a type parameter or an
/// associated type that states no constraint or base.
///
void Checker::appendWitnessesOfType(
    const CheckContext& context,
    const Value* type,
    List<const Value*>& outWitnesses)
{
    // An associated type through an abstract witness conforms to the interface of
    // each conformance requirement that its declaration states, and the reference to
    // such a requirement through the same witness is the witness of that.
    //
    if (type->valueClass == ValueClass::DynamicMemberRef)
    {
        const Value* witnessOfInterface = getBaseOfPath(type);
        const DeclBinding* associatedType = getBindingOfPath(type);
        SLANG_ASSERT(associatedType->content->contentClass == DeclContentClass::AssociatedType);
        for (const DeclBinding* requirement : associatedType->scope->bindings)
        {
            if (requirement->content->contentClass != DeclContentClass::ConformanceRequirement)
                continue;
            if (getAssociatedTypeOfConformanceRequirement(requirement) != associatedType)
                continue;
            outWitnesses.add(m_values.getDynamicMemberRef(witnessOfInterface, requirement));
        }
        return;
    }

    // A generic type parameter conforms to the interface of the constraint that it
    // states.
    //
    if (const Value* witness = findWitnessOfTypeParameter(context, type))
        outWitnesses.add(witness);
}

/// Find the witness of `proposition`, a conformance proposition whose conforming type
/// is an associated type through an abstract witness.
///
/// Returns null when no conformance requirement of the associated type states the
/// proposition. Returns the error value when none does and a diagnostic has reported
/// the base of one, which could name the interface of the proposition.
///
const Value* Checker::findWitnessOfAssociatedType(
    const CheckContext& context,
    const Value* proposition)
{
    // The witness is the one whose proposition is the proposition that we look for.
    // A base with an error could name the interface of that proposition, and a
    // diagnostic has reported it.
    //
    List<const Value*> witnesses;
    appendWitnessesOfType(
        context,
        getConformingTypeOfConformanceProposition(proposition),
        witnesses);
    bool hasWitnessWithError = false;
    for (const Value* witness : witnesses)
    {
        const Value* propositionOfWitness = getPropositionOfWitness(context, witness);
        if (propositionOfWitness == proposition)
            return witness;
        if (isValueOfClass(propositionOfWitness, ValueClass::ErrorValue))
            hasWitnessWithError = true;
    }
    return hasWitnessWithError ? m_values.getErrorValue() : nullptr;
}

MembersThroughWitness Checker::findMembersThroughWitnesses(
    const CheckContext& context,
    const Value* type,
    UnownedStringSlice name)
{
    // A type has, through each of its witnesses, the requirements of the interface
    // of that witness. A witness whose proposition has an error gives no scope, and a
    // diagnostic has reported it.
    //
    List<const Value*> witnesses;
    appendWitnessesOfType(context, type, witnesses);
    MembersThroughWitness result;
    bool hasWitnessWithError = false;
    for (const Value* witness : witnesses)
    {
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

        // Two interfaces can each require a member of the name, and nothing says
        // which of the two a term means.
        //
        if (result.kind == MembersThroughWitness::Kind::Found)
        {
            result.kind = MembersThroughWitness::Kind::Ambiguous;
            return result;
        }
        result.kind = MembersThroughWitness::Kind::Found;
        result.witness = witness;
        result.members = members;
    }

    // A witness with an error could be the one whose interface requires the member.
    //
    if (result.kind == MembersThroughWitness::Kind::None && hasWitnessWithError)
        result.kind = MembersThroughWitness::Kind::BlockedByError;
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
    AnalysisKey key;
    key.analysis = Analysis::Satisfaction;
    key.binding = getBindingOfPath(conformance);
    key.requirement = requirement;
    const Value* satisfier = requireFact(context.run, key).value;
    return substituteArgumentsOfPath(context, satisfier, conformance);
}

const Value* Checker::findWitness(const CheckContext& context, const Value* proposition)
{
    SLANG_ASSERT(isValueOfClass(proposition, ValueClass::ConformanceProposition));
    SLANG_ASSERT(isReferenceToInterface(getInterfaceOfConformanceProposition(proposition)));
    const Value* conformingType = getConformingTypeOfConformanceProposition(proposition);
    SLANG_ASSERT(!doesTypeHaveError(conformingType));

    // An associated type through an abstract witness conforms to the interface of
    // each base that its declaration states, and to no other interface.
    //
    if (conformingType->valueClass == ValueClass::DynamicMemberRef)
        return findWitnessOfAssociatedType(context, proposition);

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
                substituteArgumentsOfPath(context, constraint, referenceSoFar);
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

void Checker::reportRequirementThatCheckerDoesNotJudge(
    const CheckContext& context,
    SourceRange range)
{
    diagnoseNotSupportedYet(
        context,
        "a requirement that a term reaches through a witness and that is neither a function "
        "without generic parameters nor an associated type without a `where` clause",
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
