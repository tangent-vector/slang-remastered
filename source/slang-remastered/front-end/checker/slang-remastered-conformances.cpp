// slang-remastered-conformances.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"
#include "slang-remastered/front-end/checker/slang-remastered-lookup.h"

//
// # Checking Conformances and Finding Witnesses
//
// A *nominal type* is a struct or an enum: a type that a declaration of its own
// declares. A base of the bases clause of that declaration states an interface that the
// nominal type conforms to, and so does a base of an *extension* of the type: a
// declaration that states conformances of a type which another declaration declares.
// Collection gives each such base a declaration of its own: a *conformance*. Such a
// conformance is a stated conformance of the nominal type, and the declaration whose
// base states it is its stating declaration, as `hir.md` defines the two terms. This
// file implements the analysis about an extension, the two analyses about a
// conformance, and what the rest of the checker needs in order to work with witnesses:
//
// - `ExtendedType` computes the extended type of an extension, which a later paragraph
//   of this comment defines.
// - `ConformanceTarget` computes the proposition that the conformance states: that the
//   nominal type conforms to the interface that the base names.
// - `Satisfaction` computes what the nominal type provides for one requirement of that
//   interface, or of the interface of a base that the nominal type conforms to by
//   implication: the function that satisfies a requirement that is a function, the
//   type that satisfies an associated type, or the witness that satisfies a
//   conformance requirement.
// - `getPropositionOfWitnessParam` and `getPropositionOfConformanceRequirement`
//   compute the propositions that the analysis `Signature` asks for.
// - `findWitness` finds the witness of a proposition, and `specializeGenericAtArguments`
//   finds, for each constraint of a generic declaration, the witness that the
//   constraint holds for given generic arguments.
// - `findMembersThroughWitnesses` finds the members that a generic type parameter, an
//   associated type or the conforming type of an interface has through its
//   witnesses.
// - `substituteArgumentsOfPath`, `substituteArgumentsOfWitness` and
//   `getRequirementThroughConformance` make the substitutions that read the facts of
//   `Satisfaction`.
//
// The declarations of an interface are about a type that no declaration of the
// source text declares: its *conforming type*, which the code of the interface names
// `This`. A function of the interface that is called on an instance takes an instance
// of the conforming type. The conforming type is a parameter of the interface, beside
// the generic parameters of a generic interface, and the proposition of a conformance
// gives each of those parameters its argument: the nominal type for the
// conforming type, and the generic arguments of the base for the generic parameters.
//
// A *requirement* of an interface is something that a type provides in order to conform
// to the interface. Each member of the interface is a requirement, and a requirement is
// stated in terms of the parameters of the interface. What a nominal type must provide
// for a requirement is the requirement at the arguments that the proposition gives
// those parameters. For `interface IBox<T> { func get() -> T; }` and `struct IntBox :
// IBox<Int>`, the requirement `get` has the function type `(IntBox) -> Int` for the
// nominal type, which is its *required type*, and a function `get` of the nominal type
// with that type satisfies it.
//
// The fact of a function requirement is the reference to the member that satisfies it,
// and the checker makes no function that converts the arguments of a requirement to
// those of a member. A member therefore satisfies a function requirement only when its
// type is the required type itself. The table of values holds one value for each type,
// so that test is a comparison of two values.
//
// An *associated type* is a requirement that a conforming type name a type, as
// `associatedtype Element;` is for an interface of containers. A nominal type satisfies
// it with a member of that name that is a type: a struct, an enum or a type alias
// without generic parameters. The declarations of the interface use the associated type
// as a type, so the required type of a function can depend on what satisfies an
// associated type.
//
// A base of an associated type, as in `associatedtype Element : IShape;`, states a
// requirement of its own, a *conformance requirement*: that the type which satisfies
// the associated type conform to the interface of the base. Collection gives each such
// base a declaration of its own, and a nominal type satisfies it with a witness that
// its type for the associated type conforms to that interface.
//
// A base of an interface, as in `interface ISolid : IShape`, states a conformance
// requirement as well: that the conforming type conform to the interface of the
// base. A nominal type satisfies it with a witness that the type itself conforms to
// that interface, and a type that conforms to the interface has the requirements of the
// base through the conformance requirement.
//
// The members of an extension are there to satisfy the requirements of the conformances
// that the extension states, and a term finds none of them as a member of the type. A
// requirement with a name is satisfied by one of the *available members* of the
// conformance: a member of the stating declaration or, for a conformance that an
// extension states, a member of the extended type of the extension. The comment
// "Available Members" describes them.
//
// `hir.md` defines the *extended type* of an extension, which is the fact of
// `ExtendedType` about the extension, and the types that an extension *extends*:
// `extension Box<Int>` extends `Box<Int>` alone, and `extension<T> Box<T> : IShape`
// extends each type that `Box<T>` is at some generic arguments, as `Box<Int>` is. The
// constraints of a generic extension say for which generic arguments the extension
// states its conformances. An extension *applies* to a type when it extends the type at
// generic arguments for which each of its constraints holds. The comment "The
// Conformances That Extensions State" describes how a search finds the extensions that
// apply to a type.
//
// A *witness* is a value that shows that a type conforms to an interface, and `hir.md`
// describes its forms. The reference to a conformance of a nominal type is one, and an
// *implied witness* of a nominal type, which a later paragraph of this comment
// describes, is another. The others are *abstract witnesses*:
//
// - The reference to the *witness parameter* that collection creates for a
//   constraint of a generic declaration: the constraint that a generic type parameter
//   states after its name, or a `where` clause that states a conformance proposition
// - The reference to the *self witness parameter* of an interface, which stands for
//   the witness that the conforming type conforms to the interface
// - The reference to a conformance requirement through an abstract witness, which
//   shows that an associated type conforms to the interface of its base, or that the
//   conforming type of that witness conforms to a base of its interface
//
// A reference to a generic declaration states a witness for each constraint of the
// declaration, after the types and the compile-time values that the source text
// writes as generic arguments.
//
// A reference to a requirement through an abstract witness is a value of its own: for
// `func f<T : IBox>`, the type `T.Element` is the associated type `Element` through the
// witness parameter of `T`. The declarations of an interface reach its requirements in
// the same way, through the *self witness* of the interface, which `hir.md` describes.
// When a substitution gives the witness parameter of such a reference a conformance of
// a nominal type or an implied witness, the reference becomes what the nominal type
// provides for the requirement. The table of values reads no facts, so the checker
// passes each substitution a `RequirementReducerOfChecker`, which reads that from the
// fact of `Satisfaction`.
//
// A nominal type that conforms to an interface conforms to each base of that interface
// as well. When no stated conformance of the nominal type is a conformance to such a
// base, its conformance to the base is an *implied conformance*, which `hir.md`
// describes. No declaration states it, so its witness, an *implied witness*, is the
// reference to the conformance requirement of the base through the witness of the
// conformance that implies it. What the nominal type provides for the requirements of
// the interface of the base are further facts of `Satisfaction` about the stated
// conformance at the root of that witness, whose keys hold the implied witness. The
// stating declaration of that stated conformance counts as the stating declaration of
// the implied conformance as well.
//
// A fact about a conformance is stated in terms of the generic parameters that the
// stating declaration of the conformance can name: those of a generic nominal type
// declaration, with those of the generic declarations around it, or those of a generic
// extension.
//
// What a nominal type provides for a requirement can itself name a requirement through
// a conformance, so one such *reduction* can need another, and nothing in the language
// keeps a chain of reductions from being endless. `getRequirementThroughConformance`
// keeps the reductions that are in progress, and reports a reduction that needs itself
// and a chain that is longer than a fixed limit.
//
// A search among the abstract witnesses of a type, for a witness or for a member, has
// three problems of its own, and a section of this file solves each:
//
// - The proposition of one `where` clause can need another clause, so a search must
//   know which clauses to leave alone before it asks for their propositions. The
//   *depth* of a type and of a subject, and what the declarations alone say about
//   the interface of a clause, tell it. The comments "The Depth of a Type" and
//   "`where` Clauses That a Search Can Leave Out" describe the two.
// - Several witnesses can prove one proposition, and a type through each of them
//   would be a type of its own. The comment "One Witness for One Proposition" says
//   which of them the checker uses.
// - A type that conforms to an interface conforms to the bases of that interface, so
//   the search walks over the bases of the interfaces of the witnesses that it has.
//   `getPropositionOfConformanceRequirement` makes sure that the walk ends.
//

namespace SlangRemastered
{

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

/// Get the range at which a report about the conformance `conformance` as a whole
/// points: the base that states the conformance or, for an implied conformance, the
/// base that states the conformance at the root of its witness.
///
SourceRange getRangeOfConformance(const ConformanceOfNominalType& conformance)
{
    const DeclBinding* statedConformance =
        getBindingOfPath(getPathToStatedConformance(conformance.witness));
    return getRangeOfNode(*statedConformance->tree, statedConformance->syntaxNode);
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

/// Does `value` mention the declaration of one of `bindings`, as
/// `doesValueMentionBinding` says for one binding?
///
static bool doesValueMentionAnyBinding(
    const Value* value,
    ConstArrayView<const DeclBinding*> bindings)
{
    for (const DeclBinding* binding : bindings)
    {
        if (doesValueMentionBinding(value, binding))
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
/// parameters of declarations go?
///
/// Such code cannot name a generic type parameter of a declaration that does not lie
/// around `scope`, or the conforming type of an interface whose body does not lie
/// around `scope`, and it cannot name an associated type of either. We take it that
/// the code can name every other type.
///
bool canCodeOfScopeNameType(const Scope* scope, const Value* type)
{
    // A type is an associated type through an abstract witness, and the root of that
    // witness is a witness parameter: that of a constraint about a type parameter,
    // or the self witness parameter of an interface, which is about the conforming
    // type. So each kind of type leads to a parameter of the declaration whose code
    // can name the type.
    //
    const DeclBinding* parameter = nullptr;
    switch (type->valueClass)
    {
    case ValueClass::DirectDeclRef:
        switch (getBindingOfPath(type)->content->contentClass)
        {
        case DeclContentClass::GenericTypeParam:
        case DeclContentClass::ConformingTypeParam:
            parameter = getBindingOfPath(type);
            break;

        default:
            break;
        }
        break;

    case ValueClass::DynamicMemberRef:
        parameter = getBindingOfPath(getRootOfAbstractWitness(getBaseOfPath(type)));
        break;

    default:
        break;
    }
    if (!parameter)
        return true;

    // A generic parameter stands in the parameter scope of its generic declaration,
    // which lies around the code of that declaration. The conforming type and the
    // self witness parameter of an interface stand in the parameter scope of the
    // interface, which lies around no code: the code that can name them is the
    // code of the body of the interface, whose scope is the member scope.
    //
    const Scope* scopeOfCodeThatCanNameType = parameter->scope;
    const DeclContent* ownerOfParameter = parameter->scope->owner;
    if (ownerOfParameter->contentClass == DeclContentClass::Interface)
        scopeOfCodeThatCanNameType = ownerOfParameter->memberScope;
    for (; scope; scope = scope->parent)
    {
        if (scope == scopeOfCodeThatCanNameType)
            return true;
    }
    return false;
}

} // namespace

//
// ## The Analysis `ExtendedType`
//

AnalysisResult Checker::computeExtendedType(AnalysisRun& run)
{
    SLANG_ASSERT(run.key.analysis == Analysis::ExtendedType);
    const DeclBinding* binding = run.key.binding;
    const DeclContent* extension = getLeafContent(binding);
    auto declaration = as<CSTExtensionDeclaration>(binding->syntaxNode);
    SLANG_ASSERT(declaration);

    // The term of the extended type stands before the body of the extension, so its
    // names are looked up from the scope around the members, which holds the generic
    // parameters of the extension when it has any.
    //
    CheckContext context;
    context.run = &run;
    context.scope = extension->memberScope->parent;
    context.tree = binding->tree;

    // The error value stands for an extended type that we report, and for one that
    // holds an error which a diagnostic has already reported.
    //
    AnalysisResult result;
    result.value = m_values.getErrorValue();
    const ValueRef<ProperType> extendedType =
        checkAndGetValueOfProperTypeTerm(context, declaration->extendedType);
    if (doesValueHaveError(extendedType))
        return result;

    // A search for the stated conformances of a type looks at the extensions of a
    // nominal type alone, so we do not support an extension of any other type yet.
    //
    if (!isNominalType(extendedType))
    {
        diagnoseNotSupportedYet(
            context,
            "an extension of a type that is neither a struct nor an enum",
            getRangeOfNode(*binding->tree, declaration->extendedType));
        return result;
    }

    // An extension without generic parameters extends that one type. The checker reads
    // a `where` clause only as a constraint of a generic declaration, so it would not
    // read a clause of such an extension, and the extension would then state its
    // conformances without the condition that the clause sets.
    //
    if (binding->content->contentClass != DeclContentClass::Generic)
    {
        if (doesDeclarationStateWhereClauseWithoutWitnessParam(binding))
        {
            diagnoseNotSupportedYet(
                context,
                "a `where` clause of an extension without generic parameters",
                getRangeToReport(binding));
            return result;
        }
        result.value = extendedType;
        return result;
    }

    // A generic extension extends a type at generic arguments, and a search that finds
    // those arguments also finds the witness of each constraint of the extension, as
    // the checker does for a generic declaration that a term gives generic arguments.
    // The extension therefore has to be a declaration for which the checker takes
    // generic arguments.
    //
    switch (getObstacleToGenericArgumentsFor(binding))
    {
    case ObstacleToGenericArguments::HasPackParameter:
        diagnoseNotSupportedYet(
            context,
            "an extension with a pack parameter",
            getRangeToReport(binding));
        return result;

    case ObstacleToGenericArguments::HasWhereClauseWithoutWitnessParam:
        diagnoseNotSupportedYet(
            context,
            "an extension that states a `where` clause whose proposition is no conformance",
            getRangeToReport(binding));
        return result;

    case ObstacleToGenericArguments::None:
        break;
    }

    // The search takes the generic arguments of the extension from the type that it
    // asks about, so that type has to imply an argument for each declared parameter.
    //
    const DeclBinding* undeterminedParam =
        findDeclaredParamThatExtendedTypeDoesNotDetermine(context, binding, extendedType);
    if (undeterminedParam)
    {
        diagnoseNotSupportedYet(
            context,
            "a generic parameter of an extension that the extended type does not determine",
            getRangeToReport(undeterminedParam));
        return result;
    }
    result.value = extendedType;
    return result;
}

/// Find the first declared parameter of the generic extension of `extension` that
/// `extendedType`, the extended type of the extension, does not determine: a parameter
/// for which a type that the extension extends implies no generic argument. Returns
/// null when the extended type determines each declared parameter.
///
const DeclBinding* Checker::findDeclaredParamThatExtendedTypeDoesNotDetermine(
    const CheckContext& context,
    const DeclBinding* extension,
    const Value* extendedType)
{
    // The extension extends its extended type at its declared parameters themselves. A
    // match of the extended type with itself therefore gives a declared parameter the
    // parameter itself as its argument when the extended type determines the parameter,
    // and no argument otherwise. The match succeeds, as the assertion below says,
    // because a type agrees with itself.
    //
    List<const Value*> declaredArguments;
    const bool doesTypeAgreeWithItself = matchTypeWithExtendedTypeOfGenericExtension(
        context,
        extension,
        extendedType,
        extendedType,
        declaredArguments);
    SLANG_RELEASE_ASSERT(doesTypeAgreeWithItself);
    const ConstArrayView<const DeclBinding*> declaredParameters =
        getDeclaredParamsOfGeneric(extension->content);
    for (Index i = 0; i < declaredParameters.getCount(); i++)
    {
        if (!declaredArguments[i])
            return declaredParameters[i];
    }
    return nullptr;
}

bool Checker::checkBaseAgainstSealedInterface(
    const CheckContext& context,
    const DeclBinding* base,
    ValueRef<Interface> interfaceOfBase)
{
    // An interface without the attribute is a base of any declaration.
    //
    const DeclBinding* interfaceBinding = getBindingOfPath(interfaceOfBase);
    if (!doesInterfaceStateSealed(interfaceBinding))
        return true;

    // A declaration of the module of the interface states the interface as a base.
    //
    const DeclBinding* moduleOfInterface = getBindingOfModuleOfDeclaration(interfaceBinding);
    if (getBindingOfModuleOfDeclaration(base) == moduleOfInterface)
        return true;

    StringBuilder textOfInterface;
    appendValue(textOfInterface, interfaceOfBase);
    diagnose(
        context,
        Diagnostics::CannotInheritFromExplicitlySealedDeclarationInAnotherModule{
            .baseType = textOfInterface.produceString(),
            .moduleName = moduleOfInterface->name,
            .inheritanceDecl = getRangeOfNode(*context.tree, base->syntaxNode)});
    return false;
}

//
// ## The Analysis `ConformanceTarget`
//

AnalysisResult Checker::computeConformanceTarget(AnalysisRun& run)
{
    SLANG_ASSERT(run.key.analysis == Analysis::ConformanceTarget);
    const DeclBinding* binding = run.key.binding;

    // Collection creates a conformance for each base of a nominal type declaration or
    // of an extension, in the member scope of the declaration. The bases clause stands
    // before the body of the declaration, so its names are looked up from the scope
    // around the members, which holds the generic parameters of the declaration when it
    // has any.
    //
    const DeclContent* owner = binding->scope->owner;
    CheckContext context;
    context.run = &run;
    context.scope = binding->scope->parent;
    context.tree = binding->tree;

    // The error value stands for the proposition of a conformance that we report, and
    // of one whose base a diagnostic has already reported.
    //
    AnalysisResult result;
    result.value = m_values.getErrorValue();
    const ValueRef<Interface> interfaceOfBase = checkAndGetInterfaceOfBase(context, binding);
    if (isErrorValue(interfaceOfBase))
        return result;

    // A sealed interface takes a conformance only from a declaration of its own module.
    //
    if (!checkBaseAgainstSealedInterface(context, binding, interfaceOfBase))
        return result;

    // The conforming type of a conformance that an extension states is the extended
    // type of the extension. A diagnostic has reported an extended type that is the
    // error value.
    //
    if (owner->contentClass == DeclContentClass::Extension)
    {
        const Value* extendedType = requireFact(&run, Analysis::ExtendedType, owner->binding).value;
        if (isErrorValue(extendedType))
            return result;
        result.value = m_values.getConformanceProposition(interfaceOfBase, extendedType);
        return result;
    }

    // The conforming type of a conformance that a nominal type declaration states is
    // the nominal type as its own members see it. The reference to a nominal type is a
    // path: only the reference to a type alias can be the error value.
    //
    SLANG_ASSERT(isSameOrContainedClass(owner->contentClass, DeclContentClass::NominalType));
    const Value* conformingType = getSelfReference(context, owner->binding);
    SLANG_ASSERT(isValueOfClass(conformingType, ValueClass::Path));
    result.value = m_values.getConformanceProposition(interfaceOfBase, conformingType);
    return result;
}

ValueRef<Interface> Checker::checkAndGetInterfaceOfBase(
    const CheckContext& context,
    const DeclBinding* conformance)
{
    const DeclContent* owner = conformance->scope->owner;
    const CSTTerm* baseTerm = static_cast<const CSTTerm*>(conformance->syntaxNode);

    // A struct has no base but an interface, because the language has no inheritance of
    // structs, and an extension states conformances alone. The position of such a base
    // therefore expects an interface, as the position of a constraint does.
    //
    if (owner->contentClass != DeclContentClass::Enum)
        return checkAndGetValueOfInterfaceTerm(context, baseTerm);

    // A base of an enum can name the tag type of the enum in place of an interface, so
    // the position of such a base expects no one classifier.
    //
    const BodyNode* checkedBase = checkTermOfAnyClassifier(context, baseTerm);
    const Value* base = getValueOfTerm(context, checkedBase, Rate::Link);

    // A base that names an interface states a conformance. The error value stands in
    // for the interface of a base that a diagnostic has reported.
    //
    if (const ValueRef<Interface> interfaceOfBase = as<Interface>(base))
        return interfaceOfBase;

    // Any other base of an enum states no conformance: it names the tag type of the
    // enum, or something that no base can name.
    //
    reportBaseOfEnumThatNamesNoInterface(context, conformance, base);
    return cast<Interface>(m_values.getErrorValue());
}

bool Checker::doesLanguageAllowTagType(const Value* type)
{
    // The language allows an integer type or `Bool` as a tag type.
    //
    if (isIntegerType(type))
        return true;
    return type == getCoreType(CoreType::Bool);
}

/// Report the base of an enum that names no interface.
///
/// `conformance` is the binding that collection created for the base, and `base` is
/// the value that the term of the base denotes, which has no error and is no
/// reference to an interface.
///
void Checker::reportBaseOfEnumThatNamesNoInterface(
    const CheckContext& context,
    const DeclBinding* conformance,
    const Value* base)
{
    const DeclContent* owner = conformance->scope->owner;
    SLANG_ASSERT(owner->contentClass == DeclContentClass::Enum);
    const SourceRange rangeOfBase = getRangeOfNode(*conformance->tree, conformance->syntaxNode);
    StringBuilder textOfBase;
    appendValue(textOfBase, base);

    // A base that names a type which is no interface names the tag type of the enum:
    // the type whose values stand for the cases. A base that names anything else, such
    // as a constant, names neither of the two.
    //
    if (!ProperType::contains(base))
    {
        diagnose(
            context,
            Diagnostics::BaseOfEnumMustBeIntegerOrInterface{
                .decl = owner->binding->name,
                .baseType = textOfBase.produceString(),
                .inheritanceDecl = rangeOfBase});
        return;
    }

    // The tag type has to be the first base, so that an enum states at most one.
    // Collection puts the conformances of the bases first in the member scope, in the
    // order of the bases.
    //
    if (conformance != owner->memberScope->bindings[0])
    {
        diagnose(context, Diagnostics::TagTypeMustBeListedFirst{.inheritanceDecl = rangeOfBase});
        return;
    }

    if (!doesLanguageAllowTagType(base))
    {
        diagnose(
            context,
            Diagnostics::InvalidEnumTagType{
                .type = textOfBase.produceString(),
                .location = rangeOfBase});
        return;
    }

    // We do not read a tag type yet: an enum that we accept has the tag type `Int`,
    // which is the tag type of an enum that states none.
    //
    diagnoseNotSupportedYet(context, "an enum that states its tag type", rangeOfBase);
}

//
// ## The Analysis `Satisfaction`
//

AnalysisResult Checker::computeSatisfaction(AnalysisRun& run)
{
    SLANG_ASSERT(run.key.analysis == Analysis::Satisfaction);
    const DeclBinding* requirement = run.key.requirement;

    // Collection puts a conformance in the member scope of the declaration that states
    // it, a nominal type declaration or an extension. The functions that find the
    // available members of the conformance start from that scope.
    //
    CheckContext context;
    context.run = &run;
    context.scope = run.key.binding->scope;
    context.tree = run.key.binding->tree;

    // The fact is the error value when nothing satisfies the requirement for the
    // conformance, and when we cannot judge whether something does.
    //
    AnalysisResult result;
    result.value = m_values.getErrorValue();

    // The fact is about a stated conformance of the nominal type, or about an implied
    // conformance, whose implied witness the key then holds. The requirement of the key
    // is one of the requirements of the interface of the proposition of that
    // conformance, so the proposition is a conformance proposition:
    //
    // - For a stated conformance of the nominal type, it is the fact of
    //   `ConformanceTarget`, and the conformance has keys of `Satisfaction` only when
    //   that fact names an interface.
    // - For an implied conformance, it is the required proposition for which the
    //   fact that introduces the implied witness found a witness. That fact is the
    //   error value, and introduces nothing, when its required proposition is.
    //
    ConformanceOfNominalType conformance;
    if (run.key.impliedWitness)
    {
        conformance.witness = run.key.impliedWitness;
        conformance.proposition = getPropositionOfWitness(context, conformance.witness);
    }
    else
    {
        conformance.witness = getReferenceFromInside(context, run.key.binding);
        conformance.proposition =
            requireFact(&run, Analysis::ConformanceTarget, run.key.binding).value;
    }
    SLANG_ASSERT(isValueOfClass(conformance.proposition, ValueClass::ConformanceProposition));

    // An interface can have many requirements that we do not judge, and a report for
    // each of them would say the same thing about the conformance, so we report the
    // conformance once.
    //
    if (!doesCheckerJudgeRequirement(requirement))
    {
        // The request for the first of those requirements makes the one report, and the
        // request for each later one leaves the report to it.
        //
        if (!isFirstRequirementThatCheckerDoesNotJudge(requirement))
            return result;

        // The report points at the base that states the conformance. The report for an
        // earlier conformance of the same base points there as well, so it stands for
        // this conformance too.
        //
        if (doesEarlierConformanceHaveRequirementThatCheckerDoesNotJudge(context, conformance))
            return result;
        diagnoseNotSupportedYet(
            context,
            "a conformance to an interface with a member that is neither a function "
            "without generic parameters nor an associated type without a `where` clause",
            getRangeOfConformance(conformance));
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

    // The parser has reported a requirement that lacks its name, and no available
    // member has the name of such a requirement.
    //
    if (requirement->name.getLength() == 0)
        return result;

    // What satisfies an associated type is a type, and what satisfies a requirement
    // that is a function is a function among the available members.
    //
    if (requirement->content->contentClass == DeclContentClass::AssociatedType)
        result.value = computeSatisfactionOfAssociatedType(context, conformance, requirement);
    else
        result.value = computeSatisfactionOfFunctionRequirement(context, conformance, requirement);
    return result;
}

/// Get the fact of `Satisfaction` about a conformance of a nominal type and the
/// requirement of `requirement`, as `requireFact` gives it to the run of `context`.
/// `witnessOfConformance` is the witness of the conformance in terms of the generic
/// parameters that the stating declaration can name: the reference from inside the
/// stating declaration to a stated conformance of the nominal type, or an implied
/// witness with that reference as its root.
///
const Value* Checker::requireSatisfaction(
    const CheckContext& context,
    const Value* witnessOfConformance,
    const DeclBinding* requirement)
{
    return requireFact(
               context.run,
               getKeyOfSatisfaction(getConformanceKeyOfWitness(witnessOfConformance), requirement))
        .value;
}

/// Report that the member of `member`, which has the name `nameOfRequirement` and is an
/// available member of a conformance, is not what a requirement of that name asks for.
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

/// Report that the conformance `conformance` has no available member for a requirement
/// with the name `nameOfRequirement`.
///
void Checker::reportConformanceWithoutAvailableMemberForRequirement(
    const CheckContext& context,
    const ConformanceOfNominalType& conformance,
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
// ### Available Members
//
// The *available members* of a conformance are the members among which the checker
// looks for what satisfies a requirement with a name: the members of the stating
// declaration of the conformance and, after them, for a conformance that an extension
// states, the members of the extended type. A member of the extension stands before a
// member of the extended type, so a requirement that both could satisfy is satisfied by
// the member of the extension.
//
// Each function of this section takes a context whose scope is the member scope of the
// stating declaration of the conformance, and whose run computes a fact of
// `Satisfaction` about the conformance.
//

/// Get the extended type of an extension, when the scope of `context` is the member
/// scope of that extension. Returns null when the scope of `context` is the member
/// scope of a nominal type declaration.
///
const Value* Checker::findTypeThatExtensionOfScopeExtends(const CheckContext& context)
{
    const DeclContent* owner = context.scope->owner;
    if (owner->contentClass != DeclContentClass::Extension)
        return nullptr;

    // A conformance that an extension states has facts of `Satisfaction` only when its
    // proposition is known, and `computeConformanceTarget` gives no proposition for an
    // extension whose extended type is the error value.
    //
    const Value* extendedType =
        requireFact(context.run, Analysis::ExtendedType, owner->binding).value;
    SLANG_ASSERT(isNominalType(extendedType));
    return extendedType;
}

/// Append to `outMembers` the available members with the name `name`: those of the
/// stating declaration of the conformance, and then those of the nominal type that an
/// extension extends, each in the order of their scope.
///
void Checker::appendAvailableMembersWithName(
    const CheckContext& context,
    UnownedStringSlice name,
    List<const DeclBinding*>& outMembers)
{
    for (const DeclBinding* member : findBindingsWithName(*context.scope, name))
        outMembers.add(member);
    const Value* extendedType = findTypeThatExtensionOfScopeExtends(context);
    if (!extendedType)
        return;
    const Scope* membersOfExtendedType = getContentOfPath(extendedType)->memberScope;
    for (const DeclBinding* member : findBindingsWithName(*membersOfExtendedType, name))
        outMembers.add(member);
}

/// Find the first available member with the name `name` that can satisfy an associated
/// type: a struct, an enum or a type alias without generic parameters. Returns null
/// when no available member is such a declaration.
///
const DeclBinding* Checker::findAvailableNonGenericTypeDeclaration(
    const CheckContext& context,
    UnownedStringSlice name)
{
    List<const DeclBinding*> membersWithName;
    appendAvailableMembersWithName(context, name, membersWithName);
    for (const DeclBinding* member : membersWithName)
    {
        if (isNonGenericTypeDeclaration(member))
            return member;
    }
    return nullptr;
}

/// Get the reference to the available member `member`, in normal form, as the code of
/// the stating declaration of the conformance reaches it.
///
const Value* Checker::getReferenceToAvailableMember(
    const CheckContext& context,
    const DeclBinding* member)
{
    // The code of the stating declaration of the conformance reaches a member of that
    // declaration from inside it.
    //
    if (member->scope == context.scope)
        return getReferenceFromInside(context, member);

    // Any other available member is a member of the extended type of an extension, and
    // the code of the extension reaches it through that type.
    //
    const Value* extendedType = findTypeThatExtensionOfScopeExtends(context);
    SLANG_ASSERT(extendedType);
    return getReferenceToMember(context, extendedType, member);
}

/// Get the type of the available member `member`, which must have a fact of
/// `Signature`, as the code of the stating declaration of the conformance sees it.
///
const Value* Checker::getTypeOfAvailableMember(
    const CheckContext& context,
    const DeclBinding* member)
{
    // The fact of `Signature` about a member of the stating declaration of the
    // conformance is stated in terms of the generic parameters that the code of that
    // declaration can name, so it is the type as that code sees it.
    //
    if (member->scope == context.scope)
        return requireFact(context.run, Analysis::Signature, member).value;

    // The fact about a member of the extended type of an extension is stated in terms
    // of the generic parameters of the nominal type declaration, and the reference
    // through the extended type gives those parameters their arguments.
    //
    return getTypeOfReference(context, getReferenceToAvailableMember(context, member));
}

//
// ### Conformance Requirements
//

/// Get the *required proposition* of the conformance requirement of `requirement` for
/// the conformance `conformance`: the proposition of the requirement at the
/// conformance. For a base of the interface, it says that the nominal type of the
/// conformance conforms to the interface of the base. For a base of an associated type,
/// it says that the type with which the nominal type satisfies the associated type
/// conforms to the interface of the base. The scope of `context` must be the member
/// scope of the stating declaration of the conformance.
///
/// `requirement` must be a conformance requirement of the interface of the
/// conformance.
///
/// Returns the error value when a diagnostic has reported one of the following:
///
/// - The base that states the requirement has an error.
/// - No available member of the conformance satisfies an associated type that the
///   proposition of the requirement names: the associated type whose base states the
///   requirement, or one that the term of the base names.
///
const Value* Checker::getRequiredPropositionOfConformanceRequirement(
    const CheckContext& context,
    const ConformanceOfNominalType& conformance,
    const DeclBinding* requirement)
{
    // The fact of `Signature` about the requirement is the proposition that its base
    // states, about the conforming type of the interface or about an associated type,
    // in terms of the parameters of the interface. What the nominal type has to show is
    // that proposition at the conformance, in which the nominal type stands for the
    // conforming type, and the type that satisfies an associated type stands for that
    // associated type.
    //
    SLANG_ASSERT(requirement->content->contentClass == DeclContentClass::ConformanceRequirement);
    const Value* propositionOfRequirement =
        requireFact(context.run, Analysis::Signature, requirement).value;
    if (isErrorValue(propositionOfRequirement))
        return m_values.getErrorValue();

    // The substitution gives the error value when nothing satisfies, for the
    // conformance, an associated type that the proposition names.
    //
    return substituteArgumentsOfWitness(
        context,
        propositionOfRequirement,
        conformance.witness,
        conformance.proposition);
}

/// Does the nominal type of the conformance `conformance` lack a witness for the
/// conformance requirement of `requirement`: does
/// `findWitnessDisregardingUnreadWhereClauses` find none for the required proposition
/// of the requirement?
///
/// `requirement` must be a conformance requirement of the interface of the
/// conformance. Returns false when a diagnostic has reported why the search has no
/// answer: the required proposition is the error value, or the search returns the
/// error value.
///
bool Checker::doesConformanceLackWitnessForRequirement(
    const CheckContext& context,
    const ConformanceOfNominalType& conformance,
    const DeclBinding* requirement)
{
    const Value* requiredProposition =
        getRequiredPropositionOfConformanceRequirement(context, conformance, requirement);
    if (isErrorValue(requiredProposition))
        return false;
    return findWitnessDisregardingUnreadWhereClauses(context, requiredProposition) == nullptr;
}

/// Does the nominal type of the conformance `conformance` lack a witness for a
/// conformance requirement that the bases clause of `requirement` states and that
/// stands before `requirement` in that clause?
///
/// `requirement` must be the conformance requirement of a base of an associated type
/// of the interface of the conformance. A nominal type never lacks a witness for the
/// conformance requirement of a base of the interface itself, as
/// `computeSatisfactionOfConformanceRequirement` explains.
///
bool Checker::doesEarlierConformanceRequirementLackWitness(
    const CheckContext& context,
    const ConformanceOfNominalType& conformance,
    const DeclBinding* requirement)
{
    SLANG_ASSERT(!isConformanceRequirementOfBaseOfInterface(requirement));

    // We search again for the witness of each earlier requirement, and do not read
    // the fact of `Satisfaction` about it. That fact is the error value for a
    // requirement that lacks a witness, and also for one whose base has a diagnostic
    // of its own, which says nothing about a later base.
    //
    const ConstArrayView<const DeclBinding*> requirementsOfSameBasesClause =
        getConformanceRequirementsOfAssociatedType(
            getAssociatedTypeOfConformanceRequirement(requirement));
    for (const DeclBinding* other : requirementsOfSameBasesClause)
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
/// the requirement. The scope of `context` must be the member scope of the stating
/// declaration of the conformance.
///
/// `requirement` must be a conformance requirement of the interface of the
/// conformance.
///
/// Returns the error value, after a report, when
/// `findWitnessDisregardingUnreadWhereClauses` finds no witness of the required
/// proposition, unless the report for an earlier conformance requirement of the same
/// bases clause covers the mistake. Returns the error value without a report when the
/// required proposition is the error value, and when the search returns the error
/// value. A diagnostic has reported the cause of each.
///
const Value* Checker::computeSatisfactionOfConformanceRequirement(
    const CheckContext& context,
    const ConformanceOfNominalType& conformance,
    const DeclBinding* requirement)
{
    const Value* requiredProposition =
        getRequiredPropositionOfConformanceRequirement(context, conformance, requirement);
    if (isErrorValue(requiredProposition))
        return m_values.getErrorValue();

    // We want a report below for a nominal type that lacks the witness. We therefore do
    // not ask `findWitness`, which gives the error value for a proposition that a
    // `where` clause with a subject that we do not read could state.
    //
    const Value* witness = findWitnessDisregardingUnreadWhereClauses(context, requiredProposition);
    if (witness)
        return witness;

    // A nominal type that conforms to an interface conforms to each base of the
    // interface as well, whether or not a base states that conformance for it. For the
    // conformance requirement of such a base, the search above always has an answer: a
    // stated conformance of the nominal type for the base, or an implied witness, which
    // is the reference to this requirement through the witness of this conformance or
    // an earlier witness of the nominal type that proves the same proposition.
    //
    // The search has that answer because it gathers the reference to this
    // requirement through the witness of this conformance, unless an earlier witness
    // proves the same proposition. It gathers the reference through a witness whose
    // proposition is known, and the reference when its own proposition is known. The
    // proposition of the witness of this conformance is known, because the fact that
    // we compute has a key only then. The proposition of the reference is the
    // required proposition, which we have computed above.
    //
    // For a conformance that an extension states, the search gathers the witness of
    // this conformance when it finds that the extension applies to its own extended
    // type, at its own declared parameters. The fact of `ExtendedType` about the
    // extension is known and is no error value, because the proposition of the
    // conformance is known. For those arguments, `specializeGenericAtArguments` gives
    // the self reference of the extension without a search for the witnesses of its
    // constraints, so the extension application for them finds that the extension
    // applies, unless an error blocks its answer: a constraint of the extension has an
    // error, or this run began inside that application, which the search then reports
    // as a fact that needs an application in progress. An error that keeps the search
    // from telling whether the extension applies makes the search return the error
    // value, with which the function has returned above.
    //
    // Execution therefore reaches this point only for a base of an associated type, and
    // the assertion below depends on which witnesses the search passes over.
    //
    SLANG_ASSERT(!isConformanceRequirementOfBaseOfInterface(requirement));

    // The reports below name the conformance, or the member that satisfies the
    // associated type, and not the base that lacks a witness, so a report for a
    // second base of one bases clause would repeat the first. The first conformance
    // requirement of a bases clause that lacks a witness therefore gets the report.
    //
    if (doesEarlierConformanceRequirementLackWitness(context, conformance, requirement))
        return m_values.getErrorValue();

    // Without a witness, the type does not conform, unless a statement that we do
    // not read could be what makes it conform.
    //
    if (const char* construct = findUnreadStatementOfConformance(context, requiredProposition))
    {
        diagnoseNotSupportedYet(context, construct, getRangeOfConformance(conformance));
        return m_values.getErrorValue();
    }

    // The available member that satisfies the associated type is what does not meet the
    // requirement. The conformance has such a member, because the required proposition
    // is the error value for a conformance that has none.
    //
    const DeclBinding* associatedType = getAssociatedTypeOfConformanceRequirement(requirement);
    const DeclBinding* member =
        findAvailableNonGenericTypeDeclaration(context, associatedType->name);
    SLANG_ASSERT(member);
    reportMemberThatDoesNotMatchRequirement(context, member, associatedType->name);
    return m_values.getErrorValue();
}

//
// ### Associated Types
//

/// Compute the fact of `Satisfaction` about the conformance `conformance` and the
/// associated type of `requirement`: the type that the member with the name of the
/// associated type declares or names, among the available members of the conformance.
/// The scope of `context` must be the member scope of the stating declaration of the
/// conformance.
///
/// `requirement` must be an associated type of the interface of the conformance that
/// has a name and that the checker judges.
///
/// Returns the error value, after a report, when no available member is such a type,
/// unless the report for an earlier requirement of the same name covers the mistake.
/// Returns the error value without a report when the member is a type alias whose type
/// a diagnostic has reported.
///
const Value* Checker::computeSatisfactionOfAssociatedType(
    const CheckContext& context,
    const ConformanceOfNominalType& conformance,
    const DeclBinding* requirement)
{
    SLANG_ASSERT(requirement->content->contentClass == DeclContentClass::AssociatedType);
    SLANG_ASSERT(requirement->name.getLength() != 0);

    // The reference to a nominal type is the type that its declaration declares, and
    // the normal form of the reference to a type alias is the type that the alias
    // names. A generic declaration names a type only at generic arguments, and an
    // associated type takes none.
    //
    const UnownedStringSlice name = requirement->name;
    if (const DeclBinding* member = findAvailableNonGenericTypeDeclaration(context, name))
        return getReferenceToAvailableMember(context, member);

    // One report stands for all the requirements of a name, as it does for the
    // functions of an interface: the first of them that no available member of the
    // conformance satisfies gets it.
    //
    if (doesEarlierRequirementOfNameLackMember(context, conformance, requirement))
        return m_values.getErrorValue();

    // A member with the name that is no such type is not what the associated type
    // asks for, so we point at the first of them.
    //
    List<const DeclBinding*> membersWithName;
    appendAvailableMembersWithName(context, name, membersWithName);
    if (membersWithName.getCount() != 0)
    {
        reportMemberThatDoesNotMatchRequirement(context, membersWithName[0], name);
        return m_values.getErrorValue();
    }

    // The conformance has no available member with the name, so no member is at fault,
    // and the report points at the base that states the conformance.
    //
    reportConformanceWithoutAvailableMemberForRequirement(context, conformance, name);
    return m_values.getErrorValue();
}

//
// ### Functions
//

/// Compute the fact of `Satisfaction` about the conformance `conformance` and the
/// function of `requirement`: the reference to the available member of the conformance
/// that satisfies the requirement. The scope of `context` must be the member scope of
/// the stating declaration of the conformance.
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
    const ConformanceOfNominalType& conformance,
    const DeclBinding* requirement)
{
    // A diagnostic has reported a requirement whose type has an error. The required
    // type also has an error when it mentions an associated type that no available
    // member of the conformance satisfies, which the analysis of the fact about that
    // associated type has reported.
    //
    const Value* requiredType =
        getRequiredTypeOfFunctionRequirement(context, conformance, requirement);
    if (doesValueHaveError(requiredType))
        return m_values.getErrorValue();

    const DeclBinding* member =
        findMemberThatSatisfiesFunctionRequirement(context, conformance, requirement);
    if (!member)
    {
        reportFunctionRequirementWithoutMember(context, conformance, requirement);
        return m_values.getErrorValue();
    }
    return getReferenceToAvailableMember(context, member);
}

/// Get the *required type* of the function of `requirement` for the conformance
/// `conformance`: the type that a member of the conforming type must have in order to
/// satisfy the requirement.
///
/// `requirement` must be a function of the interface of the conformance that the
/// checker judges. The result has an error when the type of the requirement has one,
/// and when it mentions an associated type that the nominal type of the conformance
/// does not satisfy. A diagnostic has reported each of those.
///
const Value* Checker::getRequiredTypeOfFunctionRequirement(
    const CheckContext& context,
    const ConformanceOfNominalType& conformance,
    const DeclBinding* requirement)
{
    // The function type of the requirement is stated in terms of the parameters of
    // the interface, and the required type is that type at the arguments that the
    // proposition gives those parameters. The conformance itself is the argument of
    // the self witness parameter of the interface, so an associated type in the type
    // of the requirement becomes the type with which the nominal type satisfies it.
    //
    SLANG_ASSERT(isFunctionThatCheckerJudges(requirement));
    const Value* typeOfRequirement =
        requireFact(context.run, Analysis::Signature, requirement).value;
    return substituteArgumentsOfWitness(
        context,
        typeOfRequirement,
        conformance.witness,
        conformance.proposition);
}

/// Does the member of `member` satisfy the function of `requirement` for the
/// conformance `conformance`?
///
/// `member` must be an available member of the conformance that has the name of the
/// requirement. `requirement` must be a function of the interface of the conformance
/// that the checker judges.
///
bool Checker::doesMemberSatisfyFunctionRequirement(
    const CheckContext& context,
    const DeclBinding* member,
    const ConformanceOfNominalType& conformance,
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
    if (doesValueHaveError(requiredType))
        return false;
    return getTypeOfAvailableMember(context, member) == requiredType;
}

/// Find the member that satisfies the function of `requirement` for the conformance
/// `conformance`, among the available members of the conformance. The scope of
/// `context` must be the member scope of the stating declaration of the conformance.
///
/// `requirement` must be a function of the interface of the conformance that the
/// checker judges. Returns null when no member satisfies it.
///
const DeclBinding* Checker::findMemberThatSatisfiesFunctionRequirement(
    const CheckContext& context,
    const ConformanceOfNominalType& conformance,
    const DeclBinding* requirement)
{
    List<const DeclBinding*> membersWithName;
    appendAvailableMembersWithName(context, requirement->name, membersWithName);
    for (const DeclBinding* member : membersWithName)
    {
        if (doesMemberSatisfyFunctionRequirement(context, member, conformance, requirement))
            return member;
    }
    return nullptr;
}

/// Does the conformance `conformance` lack an available member for a requirement that
/// has the name of `requirement` and that stands before `requirement`: in their
/// interface, or in the interface of an earlier conformance of the same base, which
/// `appendEarlierConformancesOfSameBase` gives?
///
bool Checker::doesEarlierRequirementOfNameLackMember(
    const CheckContext& context,
    const ConformanceOfNominalType& conformance,
    const DeclBinding* requirement)
{
    // The fact of `Satisfaction` about a requirement with a name is the error value
    // when no member satisfies the requirement. This function asks only for facts
    // about requirements that stand before `requirement`, and about conformances that
    // stand before `conformance`, so its requests form no cycle among themselves. A
    // fact can still depend on itself in another way, which `requireFact` reports.
    //
    // A report about an implied conformance points at the same base or at the same
    // member as a report about the conformance that implies it, so a requirement of
    // the name in the interface of such an earlier conformance counts as well.
    //
    List<ConformanceOfNominalType> earlierConformances;
    appendEarlierConformancesOfSameBase(context, conformance, earlierConformances);
    for (const ConformanceOfNominalType& earlierConformance : earlierConformances)
    {
        const DeclContent* interfaceContent =
            getContentOfPath(getInterfaceOfConformanceProposition(earlierConformance.proposition));
        for (const DeclBinding* other : getRequirementsOfInterface(interfaceContent))
        {
            if (other->name != requirement->name)
                continue;
            const Value* satisfier =
                requireSatisfaction(context, earlierConformance.witness, other);
            if (isErrorValue(satisfier))
                return true;
        }
    }

    for (const DeclBinding* other : getRequirementsOfInterface(requirement->scope->owner))
    {
        if (other == requirement)
            return false;
        if (other->name != requirement->name)
            continue;
        const Value* satisfier = requireSatisfaction(context, conformance.witness, other);
        if (isErrorValue(satisfier))
            return true;
    }
    SLANG_UNREACHABLE("a requirement is not among the requirements of its interface");
}

/// Append to `outConformances` each conformance of the nominal type of `conformance`
/// that stands before `conformance` among the conformances that one base gives the
/// nominal type: the stated conformance at the root of the witness of `conformance`,
/// which that base states, and then each implied conformance with that root whose
/// witness `appendStatedAndImpliedWitnessesOfNominalType` gathers before the witness of
/// `conformance`. Appends nothing for a stated conformance of the nominal type. The
/// scope of `context` must be the member scope of the stating declaration.
///
/// A report about the nominal type and one of these conformances points at the base
/// that states the conformance at their root, or at an available member, whichever of
/// them the report is about.
///
void Checker::appendEarlierConformancesOfSameBase(
    const CheckContext& context,
    const ConformanceOfNominalType& conformance,
    List<ConformanceOfNominalType>& outConformances)
{
    if (!isImpliedWitness(conformance.witness))
        return;

    // The conformance at the root is a stated conformance of the nominal type, and its
    // proposition is known, because the nominal type has an implied witness through it.
    //
    const Value* statedWitness = getPathToStatedConformance(conformance.witness);
    ConformanceOfNominalType statedConformance;
    statedConformance.witness = statedWitness;
    statedConformance.proposition = getPropositionOfWitness(context, statedWitness);
    SLANG_ASSERT(isValueOfClass(statedConformance.proposition, ValueClass::ConformanceProposition));
    outConformances.add(statedConformance);

    // The implied witnesses of the nominal type stand after its stated conformances, in
    // the order in which the first witness of a proposition is chosen. One that we do
    // not find among them has no earlier conformance that we can name.
    //
    // We ignore whether an error keeps the search from telling whether an extension
    // applies. The list then lacks the conformances that such an extension would state,
    // and can hold an implied witness of a proposition that one of them would prove.
    // The implied witnesses with the root of `conformance` keep their order either way.
    // At worst we therefore name an earlier conformance that the nominal type would not
    // have if the extension applied, in a module for which a diagnostic has already
    // reported an error.
    //
    List<const Value*> witnessesOfNominalType;
    bool isBlockedByError = false;
    const Index countOfStatedWitnesses = appendStatedAndImpliedWitnessesOfNominalType(
        context,
        getConformingTypeOfConformanceProposition(conformance.proposition),
        witnessesOfNominalType,
        isBlockedByError);
    const Index indexOfConformance = witnessesOfNominalType.indexOf(conformance.witness);
    for (Index i = countOfStatedWitnesses; i < indexOfConformance; i++)
    {
        const Value* impliedWitness = witnessesOfNominalType[i];
        const Value* rootOfImpliedWitness = getPathToStatedConformance(impliedWitness);
        if (getBindingOfPath(rootOfImpliedWitness) != getBindingOfPath(statedWitness))
            continue;

        // An implied conformance has facts of `Satisfaction` only when its
        // proposition is known.
        //
        const Value* proposition = findKnownPropositionOfWitness(context, impliedWitness);
        if (!proposition)
            continue;
        ConformanceOfNominalType earlierConformance;
        earlierConformance.witness = impliedWitness;
        earlierConformance.proposition = proposition;
        outConformances.add(earlierConformance);
    }
}

/// Does the interface of a conformance that stands before `conformance`, as
/// `appendEarlierConformancesOfSameBase` gives those, have a requirement that the
/// checker does not judge?
///
bool Checker::doesEarlierConformanceHaveRequirementThatCheckerDoesNotJudge(
    const CheckContext& context,
    const ConformanceOfNominalType& conformance)
{
    List<ConformanceOfNominalType> earlierConformances;
    appendEarlierConformancesOfSameBase(context, conformance, earlierConformances);
    for (const ConformanceOfNominalType& earlierConformance : earlierConformances)
    {
        const DeclContent* interfaceContent =
            getContentOfPath(getInterfaceOfConformanceProposition(earlierConformance.proposition));
        for (const DeclBinding* other : getRequirementsOfInterface(interfaceContent))
        {
            if (!doesCheckerJudgeRequirement(other))
                return true;
        }
    }
    return false;
}

/// Does the member of `member` satisfy one of the functions among `requirements` that
/// the checker judges, for the conformance `conformance`?
///
/// `member` must be an available member of the conformance, and `requirements` must be
/// requirements of the interface of the conformance that have the name of the member.
///
bool Checker::doesMemberSatisfyAnyFunctionRequirement(
    const CheckContext& context,
    const DeclBinding* member,
    const ConformanceOfNominalType& conformance,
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
/// `context` must be the member scope of the stating declaration of the conformance.
///
/// `requirement` must be a function of the interface of the conformance that has a
/// name, that the checker judges, and whose required type has no error.
///
void Checker::reportFunctionRequirementWithoutMember(
    const CheckContext& context,
    const ConformanceOfNominalType& conformance,
    const DeclBinding* requirement)
{
    // Several requirements of an interface can have one name, as overloaded functions
    // do, and a conformance that lacks an available member for one of them usually
    // lacks the others for the same reason. One report therefore stands for all the
    // requirements of a name: the first of them that no member satisfies gets it.
    //
    if (doesEarlierRequirementOfNameLackMember(context, conformance, requirement))
        return;

    // A function whose type has an error could be the one that is meant to satisfy the
    // requirement, and a diagnostic has reported its type, so we report nothing more. A
    // generic function could satisfy the requirement at generic arguments that the
    // required type implies, when it is called in the same way as the requirement, and
    // we do not infer such arguments here yet.
    //
    List<const DeclBinding*> membersWithName;
    appendAvailableMembersWithName(context, requirement->name, membersWithName);
    const InstanceSource instanceSource = getInstanceSourceOfCallable(requirement);
    const DeclBinding* firstGenericFunction = nullptr;
    for (const DeclBinding* member : membersWithName)
    {
        if (getLeafContent(member)->contentClass != DeclContentClass::Func)
            continue;
        if (doesValueHaveError(getTypeOfAvailableMember(context, member)))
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

    // The conformance has no available member with the name of the requirement, or
    // members with the name of which none is what the requirement asks for. A member
    // that satisfies another requirement of the name is not at fault, so we point at
    // the first member that satisfies none.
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

    // Every member with the name satisfies another requirement, or the conformance has
    // no available member with the name. No member is then at fault, and the report
    // points at the base that states the conformance.
    //
    reportConformanceWithoutAvailableMemberForRequirement(context, conformance, requirement->name);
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
    const ValueRef<Interface> interfaceOfConstraint =
        checkAndGetValueOfInterfaceTerm(context, term);
    if (isErrorValue(interfaceOfConstraint))
        return m_values.getErrorValue();
    const Value* constrainedType =
        getReferenceFromInside(context, getTypeParamOfWitnessParam(binding));
    return m_values.getConformanceProposition(interfaceOfConstraint, constrainedType);
}

//
// ### The Depth of a Type
//
// The subject of one `where` clause can need another clause: the subject `C.Element`
// of `where C.Element : I` needs `where C : Container`, which gives `C` its member
// `Element`. A search among the `where` clauses about a type therefore has to know
// which clauses could be about the type before it evaluates their subjects, so that
// it leaves alone a clause whose subject is being evaluated further up the chain of
// requests. The depth of a type, which the term of a subject shows before its
// evaluation, tells it.
//
// The *depth* of a generic type parameter is 0, and the depth of an associated type
// through an abstract witness is one more than the depth of the conforming type of
// that witness: with `T : I` and `associatedtype A : J` in `I`, the depth of `T.A` is
// 1, and that of an associated type `T.A.B` of `J` is 2. The conforming type of an
// interface stands where a type parameter does, so an associated type `This.A` has
// the depth 1. The conforming type itself has no depth of its own here, because no
// `where` clause that the checker reads is about it.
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

/// Does the subject of the `where` clause of the witness parameter `witnessParam`
/// start at a type that stands for an argument, as the declarations alone show it?
///
/// The subject does when it is a name, or a chain of member accesses on a name, none
/// of them with generic arguments, and that name is the name of one generic type
/// parameter, or is the name `This` where it denotes the conforming type of an
/// interface. Only such a subject can name a generic type parameter, or an
/// associated type, as a term of the depth of that type.
///
bool Checker::doesSubjectOfWhereClauseStartAtTypeParameter(
    const CheckContext& context,
    const DeclBinding* witnessParam)
{
    auto whereClause = as<CSTWhereClause>(witnessParam->syntaxNode);
    SLANG_ASSERT(whereClause);
    auto proposition = as<CSTConformanceProposition>(whereClause->proposition);
    SLANG_ASSERT(proposition);
    const CSTTerm* term = proposition->subject;
    if (findDepthOfTerm(term) < 0)
        return false;
    while (auto memberTerm = as<CSTMemberTerm>(term))
        term = memberTerm->base;
    auto nameTerm = as<CSTNameTerm>(term);
    SLANG_ASSERT(nameTerm);

    // A name that the source text lacks is the name of nothing.
    //
    const UnownedStringSlice name = getSpellingOrEmpty(*witnessParam->tree, nameTerm->name);
    if (name.getLength() == 0)
        return false;

    // The conforming type of an interface stands where a type parameter does, and
    // the name `This` denotes it inside the interface. Inside any other declaration
    // that gives `This` a meaning, the name denotes a type that the declaration
    // declares or extends.
    //
    const Scope* scope = getScopeOfSignature(witnessParam);
    if (const DeclContent* declaration = findDeclarationThatGivesNameThisItsMeaning(scope, name))
        return declaration->contentClass == DeclContentClass::Interface;

    // We look the name up as the check of the subject does, so that the two agree about
    // what the name means: inside an extension, it can mean a member of the extended
    // type.
    //
    const LookupResult result = lookUpNameFromCode(context, scope, name).result;
    if (result.kind != LookupResultKind::OneItem)
        return false;
    return result.items[0].binding->content->contentClass == DeclContentClass::GenericTypeParam;
}

bool Checker::couldUnreadWhereClauseBeAboutType(const CheckContext& context, const Value* type)
{
    // A clause can only be about a type that its code can name.
    //
    if (!canCodeOfScopeNameType(context.scope, type))
        return false;

    // The witness parameters of the `where` clauses of a generic declaration stand
    // in the parameter scope of its generic content.
    //
    for (const Scope* scope = context.scope; scope; scope = scope->parent)
    {
        if (scope->owner->contentClass != DeclContentClass::Generic)
            continue;
        for (const DeclBinding* parameter : scope->bindings)
        {
            if (!isWitnessParamOfWhereClause(parameter))
                continue;
            if (!doesSubjectOfWhereClauseStartAtTypeParameter(context, parameter))
                return true;
        }
    }
    return false;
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
    // about the type that the subject of the clause names. This function gets the
    // witness of an associated type that the checker has built, and the checker
    // builds such a type only through a witness whose proposition is no error
    // value: `getTypeOfReference` gives the reasons. `getPropositionOfWhereClause`
    // gives a clause such a proposition only when the term of its subject has the
    // depth of the type that it names.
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
        if (!GenericTypeParamDeclContent::contains(type))
            return -1;
        return 0;

    // A requirement through a witness that names a conformance of a nominal type is
    // what the nominal type provides, so a `DynamicMemberRef` in normal form has an
    // abstract witness.
    //
    case ValueClass::DynamicMemberRef:
        if (!AssociatedTypeDeclContent::contains(type))
            return -1;
        return 1 + getDepthOfConformingTypeOfAbstractWitness(getBaseOfPath(type));

    default:
        return -1;
    }
}

/// Does the checker read the `where` clause of the witness parameter `witnessParam`,
/// whose subject names the type `conformingType`: does the subject start at a type
/// that stands for an argument, and is `conformingType` a generic type parameter or
/// an associated type of the depth of the subject?
///
bool Checker::doesCheckerReadWhereClauseAboutType(
    const CheckContext& context,
    const DeclBinding* witnessParam,
    const Value* conformingType)
{
    if (!doesSubjectOfWhereClauseStartAtTypeParameter(context, witnessParam))
        return false;
    const Index depthOfConformingType = findDepthOfTypeParameterOrAssociatedType(conformingType);
    if (depthOfConformingType < 0)
        return false;
    return depthOfConformingType == findDepthOfSubjectOfWhereClause(witnessParam);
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
    const ValueRef<ProperType> conformingType =
        checkAndGetValueOfProperTypeTerm(context, proposition->subject);
    if (isErrorValue(conformingType))
        return m_values.getErrorValue();

    // We read a clause about a generic type parameter or about an associated type,
    // whose subject names that type as a term of the depth of the type. Two reasons
    // keep us from reading any other clause. A clause about a nominal type, or about
    // another type that a declaration declares, would need a rule for which witness
    // of the type a term means: a conformance of the type, or the witness parameter
    // of the clause. And a subject that names its type in another way, as through a
    // type alias, has a term whose depth is not the depth of the type, while
    // `appendWitnessParamsOfWhereClausesOfScope` relies on the depth of the term to
    // tell which types a clause could be about.
    //
    if (!doesCheckerReadWhereClauseAboutType(context, binding, conformingType))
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
    const ValueRef<Interface> interfaceOfConstraint =
        checkAndGetValueOfInterfaceTerm(context, proposition->type);
    m_conformingTypesOfWhereClausesInProgress.removeLast();
    if (isErrorValue(interfaceOfConstraint))
        return m_values.getErrorValue();
    return m_values.getConformanceProposition(interfaceOfConstraint, conformingType);
}

const Value* Checker::getPropositionOfConformanceRequirement(
    const CheckContext& context,
    const DeclBinding* binding)
{
    const CSTTerm* term = static_cast<const CSTTerm*>(binding->syntaxNode);
    const ValueRef<Interface> interfaceOfBase = checkAndGetValueOfInterfaceTerm(context, term);
    if (isErrorValue(interfaceOfBase))
        return m_values.getErrorValue();

    // A base of the interface states that the conforming type conforms to the
    // interface of the base.
    //
    const DeclContent* interfaceContent = binding->scope->owner;
    if (isConformanceRequirementOfBaseOfInterface(binding))
    {
        // A sealed interface is a base only of an interface of its own module.
        //
        if (!checkBaseAgainstSealedInterface(context, binding, interfaceOfBase))
            return m_values.getErrorValue();

        // An interface cannot be a base of itself, directly or by way of other
        // interfaces. The proposition of such a base is the error value, so that
        // a walk over the bases of an interface, as
        // `addWitnessesOfBasesOfInterfaces` makes, never goes around a cycle of
        // interfaces: with `interface I<T> : I<W<T>>`, each step of such a walk
        // would reach another interface type, and the walk would not end.
        //
        const DeclContent* contentOfBase = getContentOfPath(interfaceOfBase);
        if (doesInterfaceReachInterfaceThroughBases(context, contentOfBase, interfaceContent))
        {
            AnalysisKey key;
            key.analysis = Analysis::Signature;
            key.binding = binding;
            StringBuilder fact;
            appendDescriptionOfFact(fact, key);
            diagnose(
                context,
                Diagnostics::CyclicDependency{
                    .fact = fact.produceString(),
                    .decl = getRangeOfNode(*context.tree, term)});
            return m_values.getErrorValue();
        }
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

bool Checker::doesInterfaceReachInterfaceThroughBases(
    const CheckContext& context,
    const DeclContent* startInterface,
    const DeclContent* targetInterface)
{
    // We walk the interfaces that the start reaches, each of them once. The list
    // holds those that the walk has found, and the loop looks at the bases of each
    // in turn, so the list grows while the walk goes on.
    //
    List<const DeclContent*> reachedInterfaces;
    reachedInterfaces.add(startInterface);
    for (Index i = 0; i < reachedInterfaces.getCount(); i++)
    {
        const DeclContent* reachedInterface = reachedInterfaces[i];
        if (reachedInterface == targetInterface)
            return true;
        for (const DeclBinding* base :
             getConformanceRequirementsOfBasesOfInterface(reachedInterface))
        {
            // The walk can run while the analysis of one of these bases does: the
            // term of a base can need a witness that the search looks for among the
            // bases of another interface. Such a base says nothing yet, and a
            // request for its fact would report a dependency that the program does
            // not have. When the base lies on a cycle of interfaces, the walk from
            // the base whose analysis began first finds the cycle, because every
            // other fact on the cycle is known, or can be computed, by then.
            //
            // The walk decides only whether the fact about a base reports a cycle of
            // interfaces, and one walk or another reports each cycle. No answer of an
            // extension application rests on which of them does, so the walk does not
            // call `keepNoAnswerOfExtensionApplicationInProgress`.
            //
            AnalysisKey key;
            key.analysis = Analysis::Signature;
            key.binding = base;
            if (m_compileScope.analyses.getStateOfEntry(key) == AnalysisEntryState::Running)
                continue;

            // A base with an error names no interface that the walk could go on to.
            //
            const Value* proposition = requireFact(context.run, key).value;
            if (!isValueOfClass(proposition, ValueClass::ConformanceProposition))
                continue;
            const DeclContent* interfaceOfBase =
                getContentOfPath(getInterfaceOfConformanceProposition(proposition));
            if (!reachedInterfaces.contains(interfaceOfBase))
                reachedInterfaces.add(interfaceOfBase);
        }
    }
    return false;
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

        // The subject of the clause is still being evaluated, so the conforming type
        // of the clause is not known. Three requests lead here. The evaluation of
        // the subject asked for the members of a type of a smaller depth. That
        // lookup asked for the proposition of another clause, which is about that
        // type. The term of the interface of the other clause now asks about
        // `type`, which the subject of this clause could name, and the proposition
        // of this clause could then depend on itself. We cannot rule that out here,
        // so the answer is that the clause could be about `type`. The witness of the
        // clause is then one whose proposition is being computed, and the
        // documentation of `appendAbstractWitnessesOfType` says what a search does
        // with such a witness.
        //
        return true;
    }

    const Value* proposition = requireFact(context.run, Analysis::Signature, witnessParam).value;
    if (isErrorValue(proposition))
        return true;
    return getConformingTypeOfConformanceProposition(proposition) == type;
}

//
// ### `where` Clauses That a Search Can Leave Out
//
// A search among the witnesses of a type asks for the proposition of each `where`
// clause that could be about the type. The proposition of one clause can need
// another: the subject `T.A` of `where T.A : J` needs the clause that gives `T` its
// member `A`, and the interface of `where T : K<T.A.B>` needs the clause about
// `T.A`. If the lookup of `A` in `T` asked for the proposition of every clause about
// `T`, it would ask for that of `T : K<T.A.B>` while the subject `T.A` is being
// evaluated, and the two clauses would each need the other, though `K` requires no
// member `A`.
//
// A search therefore first asks the declarations alone whether a clause can matter
// to it. The name at the head of the term of an interface says which interface is
// declared there, and the bases of that declaration say which other interfaces it
// reaches, all without the evaluation of a generic argument. A search for a member
// leaves out a clause whose interface, with the interfaces that it reaches,
// requires no member of the name. A search for the witness of a proposition leaves
// out a clause whose interface does not reach the declaration of the interface of
// the proposition. A clause about which the declarations alone do not say enough
// stays, and the search asks for its proposition.
//
// The lookup of the name at the head of a term is the lookup that the check of the term
// uses. Inside an extension it reaches the members of the extended type, so it asks for
// the extended type of the extension, which no `where` clause inside the extension
// helps to compute.
//

/// What a search among the abstract witnesses of a type looks for. A search that
/// names neither a member nor an interface takes every witness of the type.
///
struct WitnessSearch
{
    /// The name of the member that the search looks for through a witness, or an
    /// empty name when the search does not look for a member.
    ///
    UnownedStringSlice nameOfMember;

    /// The leaf content of the interface of the proposition whose witness the
    /// search looks for, or null when the search does not look for the witness of a
    /// proposition.
    ///
    const DeclContent* interfaceOfProposition = nullptr;
};

const DeclContent* Checker::findInterfaceThatDeclarationsShowForTerm(
    const CheckContext& context,
    const SyntaxTree& tree,
    const Scope* scope,
    const CSTTerm* term)
{
    auto nameTerm = as<CSTNameTerm>(term);
    if (!nameTerm)
        return nullptr;
    const UnownedStringSlice name = getSpellingOrEmpty(tree, nameTerm->name);
    if (name.getLength() == 0)
        return nullptr;

    // We look the name up as the check of the term does, so that the two agree about
    // what the name means: inside an extension, it can mean a member of the extended
    // type.
    //
    const LookupResult result = lookUpNameFromCode(context, scope, name).result;
    if (result.kind != LookupResultKind::OneItem)
        return nullptr;
    const DeclContent* content = getLeafContent(result.items[0].binding);
    if (content->contentClass != DeclContentClass::Interface)
        return nullptr;
    return content;
}

bool Checker::tryAppendInterfacesThatDeclarationsShowForTerm(
    const CheckContext& context,
    const SyntaxTree& tree,
    const Scope* scope,
    const CSTTerm* term,
    List<const DeclContent*>& outInterfaces)
{
    const DeclContent* interfaceOfTerm =
        findInterfaceThatDeclarationsShowForTerm(context, tree, scope, term);
    if (!interfaceOfTerm)
        return false;

    // The list grows while we walk it, and it holds each interface once, so the
    // walk ends for interfaces that are bases of one another as well.
    //
    const Index indexOfFirstInterface = outInterfaces.getCount();
    outInterfaces.add(interfaceOfTerm);
    for (Index i = indexOfFirstInterface; i < outInterfaces.getCount(); i++)
    {
        for (const DeclBinding* base :
             getConformanceRequirementsOfBasesOfInterface(outInterfaces[i]))
        {
            const DeclContent* interfaceOfBase = findInterfaceThatDeclarationsShowForTerm(
                context,
                *base->tree,
                getScopeOfSignature(base),
                static_cast<const CSTTerm*>(base->syntaxNode));
            if (!interfaceOfBase)
                return false;
            if (!outInterfaces.contains(interfaceOfBase))
                outInterfaces.add(interfaceOfBase);
        }
    }
    return true;
}

/// Does the search `search` look for a member with a name, or for a witness of a
/// proposition about an interface?
///
static bool doesSearchLookForMemberOrInterface(const WitnessSearch& search)
{
    // A search that names a member looks for that member, whether or not it also names
    // an interface.
    //
    if (search.nameOfMember.getLength() != 0)
        return true;
    return search.interfaceOfProposition != nullptr;
}

bool Checker::canSearchLeaveOutWhereClause(
    const CheckContext& context,
    const DeclBinding* witnessParam,
    const WitnessSearch& search)
{
    // A search that looks for neither a member nor an interface takes every witness of
    // the type, so every clause gives it something.
    //
    if (!doesSearchLookForMemberOrInterface(search))
        return false;

    auto whereClause = as<CSTWhereClause>(witnessParam->syntaxNode);
    SLANG_ASSERT(whereClause);
    auto proposition = as<CSTConformanceProposition>(whereClause->proposition);
    SLANG_ASSERT(proposition);
    List<const DeclContent*> interfaces;
    const bool doDeclarationsShowInterfaces = tryAppendInterfacesThatDeclarationsShowForTerm(
        context,
        *witnessParam->tree,
        getScopeOfSignature(witnessParam),
        proposition->type,
        interfaces);

    // A clause whose interfaces the declarations do not show could be about any
    // interface, so the search cannot leave the clause out.
    //
    if (!doDeclarationsShowInterfaces)
        return false;

    // A witness of the clause, or of a base that its interface reaches, proves a
    // proposition about one of these interfaces, and gives the members that one of
    // them requires.
    //
    if (search.interfaceOfProposition)
        return !interfaces.contains(search.interfaceOfProposition);
    for (const DeclContent* interfaceContent : interfaces)
    {
        if (findBindingsWithName(*interfaceContent->memberScope, search.nameOfMember).getCount() !=
            0)
            return false;
    }
    return true;
}

/// Append to `outWitnesses` the reference to the witness parameter of each `where`
/// clause of one generic declaration that is about the type `type` or could be about
/// it, and that the search `search` cannot leave out. `parameterScope` is the
/// parameter scope of the generic content of the declaration, and `depthOfType` is
/// the depth of `type`, which must be a generic type parameter or an associated
/// type.
///
void Checker::appendWitnessParamsOfWhereClausesOfScope(
    const CheckContext& context,
    const Scope* parameterScope,
    const Value* type,
    Index depthOfType,
    const WitnessSearch& search,
    List<const Value*>& outWitnesses)
{
    for (const DeclBinding* parameter : parameterScope->bindings)
    {
        if (!isWitnessParamOfWhereClause(parameter))
            continue;
        if (canSearchLeaveOutWhereClause(context, parameter, search))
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

//
// ### One Witness for One Proposition
//
// Two abstract witnesses can prove one proposition. With `interface J : I` and
// `interface K : I`, a type that conforms to `J` and to `K` conforms to `I` by way of
// either, and a `where` clause can state what a constraint or a base states already.
// A reference to a requirement holds the witness that it goes through, so `T.A`
// through each of two witnesses of one proposition would be two types. We therefore
// give each proposition about a type one witness, its *first witness*: the first of
// the witnesses of the type that prove it, in the following order.
//
// - The witnesses that the declaration of the type gives it: the conformance
//   requirements of an associated type, the constraint that a generic type parameter
//   states after its name, or the self witness of an interface
// - The witnesses of the bases of the interfaces of those witnesses, and of the bases
//   of those in turn
// - For each generic declaration around the code, from the outermost inward, the
//   witness parameters of its `where` clauses about the type, and then the witnesses
//   of the bases of their interfaces
// - The same for the generic declaration whose `where` clauses the check context states
//   to hold, when that declaration is not around the code
//
// The code of an inner declaration sees the witnesses that the code around it sees,
// in the same order, and after them those of its own `where` clauses. A proposition
// therefore has the same first witness in every piece of code that can name that
// witness. `appendAbstractWitnessesOfType` gives the witnesses of a type in that
// order, and leaves out a witness of a proposition that an earlier one proves. A
// substitution can build a reference to a conformance requirement through any
// witness, and `findFirstWitnessOfSameProposition` gives the first witness to use in
// its place.
//
// A nominal type can conform to one interface in several ways as well: by a stated
// conformance, and by implication. With `interface J : I`, a nominal type that conforms
// to `J` conforms to `I` by implication, once for each interface like `J` that it
// conforms to. The first witness of a proposition about a nominal type is the first
// stated conformance of the type that proves the proposition, in the order that the
// comment "The Conformances That Extensions State" gives: the conformances of the bases
// clause of the nominal type declaration, and then those of the extensions that apply
// to the type. When no stated conformance proves the proposition, its first witness is
// the first implied witness that proves it, in the order of a breadth-first walk over
// bases, which `appendStatedAndImpliedWitnessesOfNominalType` makes. The walk starts
// with the stated conformances of the nominal type, and visits the witnesses in the
// order in which it gathered them. For each base of the interface of the witness that
// it visits, in the order of the bases, it gathers the reference to the conformance
// requirement of that base through that witness.
//
// Two bases of a generic nominal type can state two propositions for the code of the
// stating declaration, and one proposition at some generic arguments. With `interface
// J<T> : I<T>` and `interface K : I<Int>`, the nominal type `struct S<T> : J<T>, K`
// conforms to `I<T>` and to `I<Int>`, which are one interface for `S<Int>`. The first
// witness of a proposition is the first one at the generic arguments at which the
// proposition is stated, so `getRequirementThroughConformance` looks for the first
// witness again at the generic arguments of its path.
//
// The walk passes over the bases of a witness whose proposition is being computed,
// so it then lacks the implied witnesses through that witness. An implied witness
// that the walk gathers through a later witness is then not known to be the first,
// and a search that would give it reports instead that the proposition which is
// being computed depends on itself: the computation needs a witness that, by the
// order above, could be one through its own base.
//

/// The witnesses that `appendAbstractWitnessesOfType` or
/// `appendStatedAndImpliedWitnessesOfNominalType` has gathered for one type, each with the
/// proposition that it proves.
///
struct GatheredWitnesses
{
    /// The list that holds the witnesses, from the index `indexOfFirstWitness` on.
    ///
    List<const Value*>& witnesses;

    /// The index of the first gathered witness in `witnesses`.
    ///
    Index indexOfFirstWitness = 0;

    /// The proposition of each gathered witness, in the order of the witnesses, or
    /// null for a witness whose proposition `findKnownPropositionOfWitness` does not
    /// give.
    ///
    List<const Value*> propositions;
};

const Value* Checker::findKnownPropositionOfWitness(
    const CheckContext& context,
    const Value* witness)
{
    // The proposition of a witness is not known while the analysis that computes it
    // runs. Nor is it while the substitution that states it for a reference through
    // another witness is in progress: that substitution can ask for the first
    // witness of a proposition, which gathers the witnesses of a type, and the
    // witness whose proposition is being stated can be among them.
    //
    // What the caller does without the proposition holds only while that analysis or
    // that substitution is in progress, so the checker keeps the answer of no extension
    // application that is in progress now.
    //
    if (isPropositionOfWitnessNotKnownYet(witness))
    {
        keepNoAnswerOfExtensionApplicationInProgress();
        return nullptr;
    }
    const Value* proposition = getPropositionOfWitness(context, witness);
    if (!isValueOfClass(proposition, ValueClass::ConformanceProposition))
        return nullptr;
    return proposition;
}

/// Add the witness `witness` to `gathered`, unless a gathered witness proves the
/// proposition of `witness` already.
///
void Checker::addWitnessUnlessPropositionIsProved(
    const CheckContext& context,
    GatheredWitnesses& gathered,
    const Value* witness)
{
    // A witness whose proposition is not known stays: a search has to see that the
    // proposition is being computed, or that it has an error.
    //
    const Value* proposition = findKnownPropositionOfWitness(context, witness);
    if (proposition)
    {
        if (gathered.propositions.contains(proposition))
            return;
    }
    gathered.witnesses.add(witness);
    gathered.propositions.add(proposition);
}

/// Add to `gathered`, for each of its witnesses from the index
/// `indexOfFirstWitnessToWalk` on, the witness of each base of the interface of that
/// witness, which is the reference to the conformance requirement of the base
/// through the witness. The function does the same for each witness that it adds, so
/// it reaches the bases of a base.
///
void Checker::addWitnessesOfBasesOfInterfaces(
    const CheckContext& context,
    GatheredWitnesses& gathered,
    Index indexOfFirstWitnessToWalk)
{
    // The list grows while we walk it. The walk ends, because no chain of bases
    // goes around a cycle of interfaces: the proposition of a base that closes such
    // a cycle is the error value, and we do not walk the bases of a witness whose
    // proposition is not known.
    //
    for (Index i = indexOfFirstWitnessToWalk; i < gathered.witnesses.getCount(); i++)
    {
        const Value* proposition = gathered.propositions[i - gathered.indexOfFirstWitness];
        if (!proposition)
            continue;
        const Value* witness = gathered.witnesses[i];
        const DeclContent* interfaceContent =
            getContentOfPath(getInterfaceOfConformanceProposition(proposition));
        for (const DeclBinding* requirement :
             getConformanceRequirementsOfBasesOfInterface(interfaceContent))
        {
            addWitnessUnlessPropositionIsProved(
                context,
                gathered,
                m_values.getDynamicMemberRef(witness, requirement));
        }
    }
}

/// Append to `outWitnesses` each abstract witness that the type `type` conforms to an
/// interface, for code that looks up its names from the scope of `context`, in the
/// order that the comment "One Witness for One Proposition" gives, and without a
/// witness of a proposition that an earlier witness of the list proves. The list
/// lacks the witnesses of each `where` clause that the search `search` can leave
/// out, which gives the search nothing that it looks for.
///
/// The list can hold a witness whose proposition is not known: one whose proposition
/// is being computed, which `isPropositionOfWitnessBeingComputed` tells, and one
/// whose proposition is the error value. A search of the list looks at every other
/// witness before it asks for a proposition that is being computed. When no other
/// witness gives the search what it looks for, the one whose proposition is being
/// computed could, and the request for that proposition then reports that the
/// proposition depends on itself.
///
/// Appends nothing for a type that is no generic type parameter, no associated type
/// through an abstract witness, and no conforming type of an interface.
///
void Checker::appendAbstractWitnessesOfType(
    const CheckContext& context,
    const Value* type,
    const WitnessSearch& search,
    List<const Value*>& outWitnesses)
{
    GatheredWitnesses gathered{outWitnesses, outWitnesses.getCount()};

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
            addWitnessUnlessPropositionIsProved(
                context,
                gathered,
                m_values.getDynamicMemberRef(witnessOfInterface, requirement));
        }
    }

    // A generic type parameter conforms to the interface of the constraint that it
    // states after its name.
    //
    if (const Value* witness = findWitnessOfTypeParameter(context, type))
        addWitnessUnlessPropositionIsProved(context, gathered, witness);

    // The conforming type of an interface conforms to the interface, and the self
    // witness of the interface is the witness of that. Only the code of the
    // interface can name the conforming type, and the self witness parameter is in
    // scope there.
    //
    if (const DeclBinding* selfWitnessParam = findSelfWitnessParamOfConformingType(type))
    {
        addWitnessUnlessPropositionIsProved(
            context,
            gathered,
            getReferenceFromInside(context, selfWitnessParam));
    }

    // A type that conforms to an interface conforms to each base of that interface.
    //
    addWitnessesOfBasesOfInterfaces(context, gathered, gathered.indexOfFirstWitness);

    // A `where` clause states a conformance of a generic type parameter or of an
    // associated type as well, for the code of its declaration and of each
    // declaration that the declaration holds. The witness parameters of the clauses
    // stand in the parameter scope of the generic content of the declaration, which
    // is one of the scopes around the code.
    //
    const Index depthOfType = findDepthOfTypeParameterOrAssociatedType(type);
    if (depthOfType < 0)
        return;
    List<const Scope*> parameterScopesFromInnermost;
    for (const Scope* scope = context.scope; scope; scope = scope->parent)
    {
        if (scope->owner->contentClass == DeclContentClass::Generic)
            parameterScopesFromInnermost.add(scope);
    }

    // The context can state one more generic declaration whose `where` clauses hold.
    // Its clauses come last, as those of a declaration inside the code would.
    //
    const Scope* statedScope = context.parameterScopeWhoseWhereClausesHold;
    if (statedScope)
    {
        if (!parameterScopesFromInnermost.contains(statedScope))
            parameterScopesFromInnermost.insert(0, statedScope);
    }

    // We take the clauses of the outermost declaration first, so that the code of an
    // inner declaration sees every witness that the code around it sees before a
    // witness of its own clauses.
    //
    for (Index i = parameterScopesFromInnermost.getCount() - 1; i >= 0; i--)
    {
        List<const Value*> witnessParams;
        appendWitnessParamsOfWhereClausesOfScope(
            context,
            parameterScopesFromInnermost[i],
            type,
            depthOfType,
            search,
            witnessParams);
        const Index indexOfFirstWitnessOfScope = outWitnesses.getCount();
        for (const Value* witnessParam : witnessParams)
            addWitnessUnlessPropositionIsProved(context, gathered, witnessParam);
        addWitnessesOfBasesOfInterfaces(context, gathered, indexOfFirstWitnessOfScope);
    }
}

const Value* Checker::findFirstWitnessOfSameProposition(
    const CheckContext& context,
    const Value* witness)
{
    const Value* proposition = findKnownPropositionOfWitness(context, witness);
    if (!proposition)
        return witness;

    // The first witness of the proposition is the first witness of its conforming
    // type that proves it. When the witnesses of the type hold `witness` before any
    // other witness of the proposition, `witness` is that first witness.
    //
    WitnessSearch search;
    search.interfaceOfProposition =
        getContentOfPath(getInterfaceOfConformanceProposition(proposition));
    List<const Value*> witnesses;
    appendAbstractWitnessesOfType(
        context,
        getConformingTypeOfConformanceProposition(proposition),
        search,
        witnesses);
    for (const Value* other : witnesses)
    {
        if (other == witness)
            return witness;
        if (findKnownPropositionOfWitness(context, other) == proposition)
            return other;
    }
    return witness;
}

const Value* Checker::findWitnessInPlaceOfConformanceRequirement(
    const CheckContext& context,
    const Value* witness,
    const DeclBinding* requirement)
{
    return findFirstWitnessOfSameProposition(
        context,
        m_values.getDynamicMemberRef(witness, requirement));
}

/// Append to `outWitnesses` each witness that the type `type` conforms to an interface,
/// but for the implied witnesses of a nominal type: the abstract witnesses of a generic
/// type parameter, of an associated type and of the conforming type of an interface, as
/// `appendAbstractWitnessesOfType` gives them for the search `search`, and the
/// witnesses of a nominal type that `appendStatedWitnessesOfNominalType` gives. The
/// function sets `outIsBlockedByError` as `appendStatedWitnessesOfNominalType` does.
///
/// Appends nothing for any other type.
///
void Checker::appendWitnessesOfType(
    const CheckContext& context,
    const Value* type,
    const WitnessSearch& search,
    List<const Value*>& outWitnesses,
    bool& outIsBlockedByError)
{
    appendAbstractWitnessesOfType(context, type, search, outWitnesses);
    appendStatedWitnessesOfNominalType(context, type, outWitnesses, outIsBlockedByError);
}

//
// ### The Conformances That Extensions State
//
// A nominal type conforms to the interface of each conformance that its declaration
// states, and of each conformance that an extension which applies to the type states.
// An extension stands in the scope of a module, and code sees the extensions of its own
// module and of each module that its module imports.
// `appendStatedWitnessesOfNominalType` gives the witnesses of those conformances in the
// following order, which is the order in which the first witness of a proposition about
// a nominal type is chosen:
//
// - The conformances that the declaration of the type states, in the order of its bases
//   clause
// - The conformances of each extension of the module of the code that applies to the
//   type, in the order of the extensions in the module, and for each extension in the
//   order of its bases clause
// - The conformances of each extension of an imported module that applies to the type,
//   in the order of the imports
//
// The witness of a conformance that an extension states is the path to the conformance
// through the extension, at the generic arguments at which the extension applies to the
// type.
//
// Whether an extension applies to a type follows from the fact of `ExtendedType` about
// the extension, and the computation of that fact can itself ask for the witnesses of a
// type: the extended type `Box<V<S>>` needs a witness that `S` conforms to `I`, for
// `struct V<T : I>`. A search therefore first judges from the syntax of the term of the
// extended type alone, without evaluating it, whether the extension could extend the
// type, and requires the fact only when it could. A search can still meet an extension
// whose fact is being computed. When the computation of the fact itself makes the
// search, the search passes over that extension: the computation needs the answer of
// the search, so an answer that used the extension would make the extended type depend
// on a conformance that the extension itself states. When the search belongs to another
// fact that the computation asked for, that fact and the extended type need each other,
// and the request for the fact of `ExtendedType` reports the cycle.
//
// A generic extension applies to a type at the generic arguments that the match of the
// type with the extended type gives, when each constraint of the extension has a
// witness for those arguments. The computation that decides this for one extension, one
// type and the code of one scope is an *extension application*. A constraint can be
// about a type that the extension itself has to apply to. With
//
//     interface I {}
//     interface IHasA { associatedtype A; }
//     struct Box<T> {}
//     extension<T : IHasA> Box<T> : I where T.A : I {}
//     struct S : IHasA { typealias A = Box<S>; }
//
// the extension applies to `Box<S>` when `S.A`, which is `Box<S>`, conforms to `I`. The
// extension application for `Box<S>` then needs its own answer. No finite chain of
// statements shows that the extension applies to `Box<S>`, so it does not: a search
// that an application makes for its own answer passes over the extension.
//
// A fact that the checker computes inside an application can need the answer of that
// application as well, as the proposition of a base of `S` would if the base named a
// type that takes a witness that `Box<S>` conforms to `I`. The application asked for
// the fact, and the fact asks for the answer of the application, so the two need each
// other. The fact cannot use what a search finds when it passes over the extension: the
// fact stays for the whole compile, and that finding holds only while the application
// is in progress. We therefore report the two as a cyclic dependency, and the answer of
// the application is blocked by an error from then on.
//
// The scope is part of what an application is. A request for the same extension and the
// same type from the code of another scope is another application, which the checker
// carries out while the first one is in progress, and in which no search passes over
// the extension on account of the first one.
//
// A chain of applications can also go on without one of them coming up again: with
// `struct S<X> : IHasA { typealias A = Box<S<S<X>>>; }` in place of `S`, each
// application needs one for a larger type. We cannot tell such a chain from a long one
// that ends, so we follow a chain up to a fixed length, and report a longer one.
//
// One application can come up many times while another is in progress. A search gathers
// the stated conformances of a type once to look for the one that proves its
// proposition and, when it finds none, a second time with the implied witnesses, and
// each time it asks about every extension that could apply. An application can
// therefore ask for the next one of a chain twice, and the number of applications would
// then double with each link of the chain. We therefore keep the answers of the
// applications that have ended, for as long as an application is in progress.
//
// An answer can depend on a computation that is in progress: a search passed over
// something while the checker found the answer, and the answer then holds only while
// that computation is in progress. For an answer that depends on applications in
// progress, we record how many of them have to be in progress for it to hold. When the
// last of those ends, its answer says whether the kept answer still holds. A search
// that passed over the extension of that application took it that the extension does
// not apply. When the application finds exactly that, the search took what is the case,
// and the kept answer goes on holding for as long as the applications before that one
// are in progress. We drop the kept answer when the application finds anything else.
// Dropping it in every case would have a graph of applications that need one another
// compute each answer again for each path through the graph. We keep no answer that
// depends on another kind of computation in progress, because nothing tells us when
// that computation ends.
//
// Each search that passes over something because a computation is in progress must
// therefore record it, so that no kept answer that rests on what the search found
// outlives that computation. A search that passes over the extension of an application
// in progress, or that uses a kept answer, calls
// `recordThatAnswersInProgressDependOnFirstApplications`. A search that passes over
// something because any other computation is in progress calls
// `keepNoAnswerOfExtensionApplicationInProgress`.
//
// The kept answers do not bound the work for every program. Several extensions can
// state one conformance of a type, with constraints that lead to one another. An answer
// that the checker found while a search passed over one of them can then differ from
// the answer after that application has ended with an extension that applies, so the
// checker finds it again, and the number of applications can grow with the number of
// paths through those extensions. We therefore count the applications that begin while
// one application is in progress, and report a count above a fixed limit, which is far
// above what we expect a program to need. We look no further after that report: the
// answer of every application that is asked for from then on is blocked by an error.
//

/// Could the extension of `extension` extend a nominal type whose declaration has the
/// name `nameOfType`, as far as the term of its extended type shows without an
/// evaluation?
///
/// Returns false only for a term that is a name, with or without generic arguments,
/// which differs from `nameOfType` and for which a lookup finds nominal type
/// declarations alone. The function takes it that an extension with any other term
/// could extend the type.
///
static bool couldExtensionExtendTypeWithName(
    const DeclBinding* extension,
    UnownedStringSlice nameOfType)
{
    auto declaration = as<CSTExtensionDeclaration>(extension->syntaxNode);
    SLANG_ASSERT(declaration);

    // We compare a name alone. A member access ends in a name as well, but the lookup
    // of that name starts at what the base of the access denotes, which we cannot tell
    // without evaluating the base, and a term of any other form has no name to compare.
    // Such a term counts as one that could extend the type.
    //
    auto nameTerm = as<CSTNameTerm>(declaration->extendedType);
    if (!nameTerm)
        return true;
    const UnownedStringSlice name = getSpellingOrEmpty(*extension->tree, nameTerm->name);
    if (name == nameOfType)
        return true;

    // A name that differs from the name of the type names another type when it is the
    // name of a nominal type declaration. Any other name could stand for the type: we
    // cannot tell what a type alias names without evaluating it, and a generic type
    // parameter stands for every type. A name that finds nothing, or something that is
    // no type, makes the extended type the error value, and so does a missing name. A
    // diagnostic has reported such an extension, and the request for the fact about it
    // gives the error value, after which a search reports nothing more. Such an
    // extension therefore counts as one that could extend the type, so that the search
    // asks for the fact. The names of the term are looked up from the scope around the
    // members of the extension.
    //
    const Scope* scopeOfTerm = getLeafContent(extension)->memberScope->parent;
    const LookupResult result = lookUpName(scopeOfTerm, name);
    for (const LookupItem& item : result.items)
    {
        const DeclContentClass classOfItem = getLeafContent(item.binding)->contentClass;
        if (!isSameOrContainedClass(classOfItem, DeclContentClass::NominalType))
            return true;
    }
    return result.items.getCount() == 0;
}

/// Append to `outWitnesses` the witness of each stated conformance of the nominal type
/// `type`, for code that looks up its names from the scope of `context`, in the order
/// that the comment "The Conformances That Extensions State" gives: the path to each
/// conformance that the declaration of the type states, and then the path to each
/// conformance that an extension which applies to the type states. Appends nothing for
/// a type that is no nominal type.
///
/// The function sets `outIsBlockedByError` when a diagnostic has reported an error that
/// keeps it from telling whether an extension applies to the type, and leaves
/// `outIsBlockedByError` as it is otherwise. The list then lacks the conformances of
/// that extension.
///
void Checker::appendStatedWitnessesOfNominalType(
    const CheckContext& context,
    const Value* type,
    List<const Value*>& outWitnesses,
    bool& outIsBlockedByError)
{
    if (!isNominalType(type))
        return;

    // Collection puts the conformances that a nominal type declaration states among the
    // members of the declaration.
    //
    for (const DeclBinding* member : getContentOfPath(type)->memberScope->bindings)
    {
        if (member->content->contentClass != DeclContentClass::Conformance)
            continue;
        outWitnesses.add(m_values.getStaticMemberRef(type, member));
    }

    // The member scope of a module is the outermost scope around each scope of the
    // module, and it names the member scopes of the modules that it imports. We ask
    // about each extension of the module and of the modules that it imports, whatever
    // interfaces its bases name: a conformance to one interface implies one to each
    // base of that interface, so we cannot tell from the names of the bases alone that
    // an extension states nothing that a search looks for.
    //
    const Scope* scopeOfModule = context.scope;
    while (scopeOfModule->parent)
        scopeOfModule = scopeOfModule->parent;
    List<const Scope*> scopesOfModules;
    scopesOfModules.add(scopeOfModule);
    for (const Scope* importedScope : scopeOfModule->importedScopes)
        scopesOfModules.add(importedScope);
    for (const Scope* scope : scopesOfModules)
    {
        for (const DeclBinding* binding : scope->bindings)
        {
            if (getLeafContent(binding)->contentClass != DeclContentClass::Extension)
                continue;
            appendWitnessesThatExtensionStatesForType(
                context,
                binding,
                type,
                outWitnesses,
                outIsBlockedByError);
        }
    }
}

/// Append to `outWitnesses` the path to each conformance that the extension of
/// `extension` states, at the generic arguments at which the extension applies to the
/// nominal type `type`, in the order of the bases clause of the extension. Appends
/// nothing for an extension that does not apply to the type.
///
/// The function also appends nothing for an extension that it passes over, as the
/// comment "The Conformances That Extensions State" describes: one whose fact of
/// `ExtendedType` the run of `context` is computing, and one whose extension
/// application for the type is in progress. Such an extension can turn out to apply
/// once that computation has ended, and the function records that what the checker
/// computes at this point depends on the computation.
///
/// The function sets `outIsBlockedByError` when a diagnostic has reported an error that
/// keeps it from telling whether the extension applies to the type, and leaves
/// `outIsBlockedByError` as it is otherwise. It appends nothing then.
///
void Checker::appendWitnessesThatExtensionStatesForType(
    const CheckContext& context,
    const DeclBinding* extension,
    const Value* type,
    List<const Value*>& outWitnesses,
    bool& outIsBlockedByError)
{
    // Collection puts the conformances that an extension states first among its
    // members, so an extension whose first member is no conformance states none.
    //
    const ConstArrayView<const DeclBinding*> members =
        getLeafContent(extension)->memberScope->bindings;
    if (members.getCount() == 0)
        return;
    if (members[0]->content->contentClass != DeclContentClass::Conformance)
        return;

    // We ask for the fact of `ExtendedType` only about an extension that could extend
    // the type. We pass over an extension whose fact the run of `context` is computing,
    // as the comment "The Conformances That Extensions State" explains. When another
    // run is computing the fact, the request below reports that the fact of
    // `ExtendedType` and the fact that the run of `context` computes need each other,
    // and gives the error value.
    //
    if (!couldExtensionExtendTypeWithName(extension, getBindingOfPath(type)->name))
        return;
    AnalysisKey key;
    key.analysis = Analysis::ExtendedType;
    key.binding = extension;
    if (context.run->key == key)
    {
        keepNoAnswerOfExtensionApplicationInProgress();
        return;
    }

    // An extension whose extended type is the error value could extend the type, and a
    // diagnostic has reported it.
    //
    const Value* extendedType = requireFact(context.run, key).value;
    if (isErrorValue(extendedType))
    {
        outIsBlockedByError = true;
        return;
    }

    // An extension without generic parameters applies to the one type that it extends,
    // and its reference states no generic arguments.
    //
    const Value* referenceToExtension = nullptr;
    if (extension->content->contentClass != DeclContentClass::Generic)
    {
        if (extendedType != type)
            return;
        referenceToExtension = getReferenceFromInside(context, extension);
    }
    else
    {
        referenceToExtension = findReferenceToGenericExtensionThatAppliesToType(
            context,
            extension,
            extendedType,
            type,
            outIsBlockedByError);
        if (!referenceToExtension)
            return;
    }

    for (const DeclBinding* member : members)
    {
        if (member->content->contentClass != DeclContentClass::Conformance)
            break;
        outWitnesses.add(m_values.getStaticMemberRef(referenceToExtension, member));
    }
}

/// Does `answer` say that the extension of its application does not apply to the type,
/// and not that the checker cannot tell?
///
static bool isAnswerThatExtensionDoesNotApply(const AnswerOfExtensionApplication& answer)
{
    if (answer.reference)
        return false;
    return !answer.isBlockedByError;
}

/// Find the reference to the generic extension of `extension` at the generic arguments,
/// and at the witnesses of its constraints, at which the extension applies to the
/// nominal type `type`. `extendedType` is the fact of `ExtendedType` about the
/// extension, which must not be the error value.
///
/// Returns null when the extension does not apply to the type. Also returns null when
/// the extension application for the type is in progress and a search of that
/// application asks: the function then passes over the extension, and records that what
/// the checker computes at this point depends on the application.
///
/// Also returns null, and sets `outIsBlockedByError`, when a diagnostic has reported
/// what keeps the function from telling whether the extension applies, as
/// `answerExtensionApplication` describes. The function leaves `outIsBlockedByError` as
/// it is otherwise.
///
const Value* Checker::findReferenceToGenericExtensionThatAppliesToType(
    const CheckContext& context,
    const DeclBinding* extension,
    const Value* extendedType,
    const Value* type,
    bool& outIsBlockedByError)
{
    // The match gives the generic arguments at which the extended type could be the
    // type. The extended type determines each declared parameter, because the fact of
    // `ExtendedType` is the error value otherwise, so the match gives each of them an
    // argument.
    //
    List<const Value*> declaredArguments;
    const bool doesTypeAgreeWithExtendedType = matchTypeWithExtendedTypeOfGenericExtension(
        context,
        extension,
        extendedType,
        type,
        declaredArguments);
    if (!doesTypeAgreeWithExtendedType)
        return nullptr;

    // A diagnostic has reported an application that the checker cannot decide, and the
    // search reports nothing more about it.
    //
    ExtensionApplication application;
    application.extension = extension;
    application.type = type;
    application.scope = context.scope;
    if (hasReportedExtensionApplication(context, application))
    {
        outIsBlockedByError = true;
        return nullptr;
    }

    // An application in progress that asks for its own answer finds that the extension
    // does not apply, and a fact that the checker computes inside the application
    // cannot use that answer, as the comment "The Conformances That Extensions State"
    // explains. The run of such a fact began after the application did, so it is
    // another run than the one that the application began in.
    //
    const Index indexOfApplication = findIndexOfExtensionApplicationInProgress(application);
    if (indexOfApplication != -1)
    {
        if (context.run != m_extensionApplicationsInProgress[indexOfApplication].run)
        {
            reportFactThatNeedsExtensionApplicationInProgress(context, indexOfApplication);
            outIsBlockedByError = true;
            return nullptr;
        }
        recordThatAnswersInProgressDependOnFirstApplications(indexOfApplication + 1);
        return nullptr;
    }

    // An application that ended while another one was in progress can have left its
    // answer among the kept answers. The answers that the checker is finding now come
    // to depend on the applications in progress that the kept answer depends on.
    //
    for (const AnswerOfExtensionApplication& keptAnswer : m_answersOfExtensionApplications)
    {
        if (!(keptAnswer.application == application))
            continue;
        recordThatAnswersInProgressDependOnFirstApplications(
            keptAnswer.requiredCountOfApplicationsInProgress);
        if (keptAnswer.isBlockedByError)
            outIsBlockedByError = true;
        return keptAnswer.reference;
    }

    const AnswerOfExtensionApplication answer = answerExtensionApplication(
        context,
        application,
        extendedType,
        makeConstArrayView(declaredArguments.getBuffer(), declaredArguments.getCount()));

    // The application has ended. The answers are of no use once no application is in
    // progress.
    //
    const Index countOfApplicationsInProgress = m_extensionApplicationsInProgress.getCount();
    if (countOfApplicationsInProgress == 0)
    {
        m_answersOfExtensionApplications.clear();
        if (answer.isBlockedByError)
            outIsBlockedByError = true;
        return answer.reference;
    }

    // The applications that the new answer depends on began before its own application
    // did, so they are among those that are still in progress. We can keep the answer
    // for as long as they are, unless it also depends on another computation in
    // progress.
    //
    SLANG_ASSERT(answer.requiredCountOfApplicationsInProgress <= countOfApplicationsInProgress);
    const bool canKeepAnswer = !answer.dependsOnOtherComputationInProgress;

    // A kept answer that needs the application to be in progress rests on searches that
    // passed over the extension, which took it that the extension does not apply to the
    // type. The kept answer goes on holding, for the applications that are still in
    // progress, when that is what the application has found, and it no longer holds
    // otherwise. A new answer that depends on another computation in progress confirms
    // nothing.
    //
    bool doesAnswerConfirmSearchesThatPassedOver = false;
    if (canKeepAnswer)
        doesAnswerConfirmSearchesThatPassedOver = isAnswerThatExtensionDoesNotApply(answer);
    for (Index i = m_answersOfExtensionApplications.getCount() - 1; i >= 0; i--)
    {
        AnswerOfExtensionApplication& keptAnswer = m_answersOfExtensionApplications[i];
        if (keptAnswer.requiredCountOfApplicationsInProgress <= countOfApplicationsInProgress)
            continue;
        if (doesAnswerConfirmSearchesThatPassedOver)
            keptAnswer.requiredCountOfApplicationsInProgress = countOfApplicationsInProgress;
        else
            m_answersOfExtensionApplications.fastRemoveAt(i);
    }
    if (canKeepAnswer)
        m_answersOfExtensionApplications.add(answer);
    if (answer.isBlockedByError)
        outIsBlockedByError = true;
    return answer.reference;
}

/// Does `reportedApplications` hold `application`, or an extension application of the
/// same extension and the same type for the code of another scope?
///
static bool doReportedExtensionApplicationsCover(
    const List<ExtensionApplication>& reportedApplications,
    const ExtensionApplication& application)
{
    for (const ExtensionApplication& reported : reportedApplications)
    {
        if (reported.extension != application.extension)
            continue;
        if (reported.type == application.type)
            return true;
    }
    return false;
}

/// Has a diagnostic that stands for the run of `context` reported that the checker
/// cannot decide the extension application `application`, or one of the same extension
/// and the same type for the code of another scope? The answer of `application` is then
/// blocked by an error.
///
/// A diagnostic stands for a run when a run that has ended reported it, or when the run
/// itself reported it in its current universe or in a universe around that one. Such a
/// report names the extension and the type, and not the scope, so one report says
/// everything about the applications of every scope.
///
bool Checker::hasReportedExtensionApplication(
    const CheckContext& context,
    const ExtensionApplication& application) const
{
    for (const UniverseContents* universe = context.run->contentsOfCurrentUniverse; universe;
         universe = universe->outer)
    {
        if (doReportedExtensionApplicationsCover(
                universe->reportedExtensionApplications,
                application))
        {
            return true;
        }
    }
    return doReportedExtensionApplicationsCover(m_reportedExtensionApplications, application);
}

/// Has a diagnostic that stands for the run of `context`, in the sense of
/// `hasReportedExtensionApplication`, reported that too many extension applications
/// began while one was in progress?
///
bool Checker::hasReportedTooManyExtensionApplications(const CheckContext& context) const
{
    for (const UniverseContents* universe = context.run->contentsOfCurrentUniverse; universe;
         universe = universe->outer)
    {
        if (universe->hasReportedTooManyExtensionApplications)
            return true;
    }
    return m_hasReportedTooManyExtensionApplications;
}

/// Find the index of `application` among the extension applications in progress.
/// Returns -1 when the application is not in progress.
///
Index Checker::findIndexOfExtensionApplicationInProgress(
    const ExtensionApplication& application) const
{
    for (Index i = 0; i < m_extensionApplicationsInProgress.getCount(); i++)
    {
        if (m_extensionApplicationsInProgress[i].application == application)
            return i;
    }
    return -1;
}

/// Record that what the checker computes at this point holds only while the first
/// `requiredCount` extension applications in progress stay in progress: a search has
/// passed over the last of them, or has used a kept answer that depends on them.
///
void Checker::recordThatAnswersInProgressDependOnFirstApplications(Index requiredCount)
{
    // The checker is finding the answer of each application that began after those
    // `requiredCount`, so each of those answers comes to depend on them. The answers of
    // those `requiredCount` applications do not. A search passed over the last of them,
    // now or while the checker found the kept answer that a search has used, and it did
    // so in order that the answer of that application does not rest on itself. An
    // earlier one goes on when the later ones have ended, and uses the answers that
    // they have then. A kept answer that depends on no application in progress gives a
    // `requiredCount` of zero, which records nothing.
    //
    for (Index i = requiredCount; i < m_extensionApplicationsInProgress.getCount(); i++)
    {
        ExtensionApplicationInProgress& inProgress = m_extensionApplicationsInProgress[i];
        if (inProgress.requiredCountOfApplicationsInProgress < requiredCount)
            inProgress.requiredCountOfApplicationsInProgress = requiredCount;
    }
}

/// Record that what the checker computes at this point holds only while a computation
/// that is no extension application is in progress, so that the checker keeps the
/// answer of no extension application that is in progress at this point.
///
void Checker::keepNoAnswerOfExtensionApplicationInProgress()
{
    // The checker is finding the answer of each application in progress at this point,
    // so each of those answers comes to depend on the other computation.
    //
    for (ExtensionApplicationInProgress& inProgress : m_extensionApplicationsInProgress)
        inProgress.dependsOnOtherComputationInProgress = true;
}

/// Report that the fact of the run of `context` and the extension application in
/// progress at the index `indexOfApplication` need each other: the run began inside the
/// application, and asks for the answer of the application. The function records the
/// application as reported, so the answer of the application is blocked by an error
/// from then on.
///
void Checker::reportFactThatNeedsExtensionApplicationInProgress(
    const CheckContext& context,
    Index indexOfApplication)
{
    const ExtensionApplicationInProgress inProgress =
        m_extensionApplicationsInProgress[indexOfApplication];
    const ExtensionApplication& application = inProgress.application;
    StringBuilder textOfType;
    appendValue(textOfType, application.type);

    // We describe the application in two ways. A part of the report that points at the
    // extension calls it "this extension". A part that points at the declaration of a
    // fact cannot, so it speaks of "an extension".
    //
    StringBuilder textAtExtension;
    textAtExtension << "whether this extension applies to type '" << textOfType << "'";
    StringBuilder textElsewhere;
    textElsewhere << "whether an extension applies to type '" << textOfType << "'";
    const String descriptionAtExtension = textAtExtension.produceString();
    const String descriptionElsewhere = textElsewhere.produceString();
    Diagnostics::CyclicDependency diagnostic{
        .fact = descriptionAtExtension,
        .decl = getRangeToReport(application.extension)};

    // The notes walk the cycle in the order of the requests: from the application,
    // through each run that began inside it, to the run of `context`, which asks for
    // the application again. Each run asked for the next one, and the application asked
    // for the first of them.
    //
    List<AnalysisRun*> runsOfCycle;
    for (AnalysisRun* run = context.run; run != inProgress.run; run = run->requester)
    {
        SLANG_ASSERT(run);
        runsOfCycle.add(run);
    }
    String dependentFact = descriptionAtExtension;
    SourceRange rangeOfDependent = getRangeToReport(application.extension);
    for (Index i = runsOfCycle.getCount() - 1; i >= 0; i--)
    {
        const AnalysisKey& neededKey = runsOfCycle[i]->key;
        StringBuilder textOfNeededFact;
        appendDescriptionOfFact(textOfNeededFact, neededKey);
        const String neededFact = textOfNeededFact.produceString();
        diagnostic.dependencies.add(Diagnostics::CyclicDependency::Dependency{
            .dependentFact = dependentFact,
            .neededFact = neededFact,
            .dependent = rangeOfDependent});
        dependentFact = neededFact;
        rangeOfDependent = getRangeToReport(neededKey.binding);
    }
    diagnostic.dependencies.add(Diagnostics::CyclicDependency::Dependency{
        .dependentFact = dependentFact,
        .neededFact = descriptionElsewhere,
        .dependent = rangeOfDependent});
    diagnose(context, diagnostic);
    context.run->contentsOfCurrentUniverse->reportedExtensionApplications.add(application);
}

/// Carry out the extension application `application`, which must not be in progress and
/// whose scope must be the scope of `context`, and return its answer. `extendedType` is
/// the fact of `ExtendedType` about the extension, and `declaredArguments` are the
/// generic arguments that the match of the type with `extendedType` gives the declared
/// parameters of the extension.
///
/// The answer has a reference when the extension applies to the type. The answer is
/// blocked by an error when a diagnostic has reported what keeps the checker from
/// telling whether the extension applies:
///
/// - An error in a constraint of the extension, or in a base or a `where` clause that
///   could give a constraint its witness
/// - A chain of `kMaxCountOfExtensionApplicationsInProgress` extension applications
///   that needs one more, which the function reports once for the application that
///   began the chain
/// - More than `kMaxCountOfExtensionApplicationsOfOutermostOne` extension applications
///   that began while one was in progress, which the function reports once, and after
///   which every answer that it gives is of this kind
/// - A fact that the checker computes inside the application and that needs the answer
///   of the application
///
AnswerOfExtensionApplication Checker::answerExtensionApplication(
    const CheckContext& context,
    const ExtensionApplication& application,
    const Value* extendedType,
    ConstArrayView<const Value*> declaredArguments)
{
    SLANG_ASSERT(application.scope == context.scope);
    AnswerOfExtensionApplication answer;
    answer.application = application;

    // After the report of too many applications, we look no further, as the comment
    // "The Conformances That Extensions State" explains.
    //
    if (hasReportedTooManyExtensionApplications(context))
    {
        answer.isBlockedByError = true;
        return answer;
    }
    if (m_extensionApplicationsInProgress.getCount() >= kMaxCountOfExtensionApplicationsInProgress)
    {
        // The report is about the application that began the chain, because the code of
        // the module led to that one directly. The type of the one that we refuse here
        // can be one that only the chain has built. The answer of the application that
        // began the chain is blocked by an error from then on, and that application can
        // lead to many chains that are too long, which the one report covers.
        //
        const ExtensionApplication firstApplication =
            m_extensionApplicationsInProgress[0].application;
        answer.isBlockedByError = true;
        if (hasReportedExtensionApplication(context, firstApplication))
            return answer;
        StringBuilder textOfType;
        appendValue(textOfType, firstApplication.type);
        diagnose(
            context,
            Diagnostics::ChainOfExtensionApplicationsTooLong{
                .type = textOfType.produceString(),
                .limit = String(int64_t(kMaxCountOfExtensionApplicationsInProgress)),
                .decl = getRangeToReport(firstApplication.extension)});
        context.run->contentsOfCurrentUniverse->reportedExtensionApplications.add(firstApplication);
        return answer;
    }

    // We count the applications that begin while the outermost one is in progress,
    // which is the one that began while no other was in progress. A count above the
    // limit gets one report, about the outermost application, unless a diagnostic has
    // reported that application already, as it has for a chain that is too long.
    //
    if (m_extensionApplicationsInProgress.getCount() == 0)
        m_countOfExtensionApplicationsOfOutermostOne = 0;
    const Index limit = kMaxCountOfExtensionApplicationsOfOutermostOne;
    if (m_countOfExtensionApplicationsOfOutermostOne >= limit)
    {
        context.run->contentsOfCurrentUniverse->hasReportedTooManyExtensionApplications = true;
        answer.isBlockedByError = true;
        const ExtensionApplication outermostApplication =
            m_extensionApplicationsInProgress[0].application;
        if (hasReportedExtensionApplication(context, outermostApplication))
            return answer;
        StringBuilder textOfType;
        appendValue(textOfType, outermostApplication.type);
        diagnose(
            context,
            Diagnostics::TooManyExtensionApplications{
                .type = textOfType.produceString(),
                .limit = String(int64_t(limit)),
                .decl = getRangeToReport(outermostApplication.extension)});
        context.run->contentsOfCurrentUniverse->reportedExtensionApplications.add(
            outermostApplication);
        return answer;
    }
    m_countOfExtensionApplicationsOfOutermostOne++;

    // The search for the witnesses of the constraints can ask whether an extension
    // applies to another type, so the applications in progress are a chain in which
    // each needs the next.
    //
    ExtensionApplicationInProgress inProgress;
    inProgress.application = application;
    inProgress.run = context.run;
    m_extensionApplicationsInProgress.add(inProgress);
    answer =
        decideExtensionApplicationInProgress(context, application, extendedType, declaredArguments);
    const ExtensionApplicationInProgress& ended = m_extensionApplicationsInProgress.getLast();
    answer.requiredCountOfApplicationsInProgress = ended.requiredCountOfApplicationsInProgress;
    answer.dependsOnOtherComputationInProgress = ended.dependsOnOtherComputationInProgress;
    m_extensionApplicationsInProgress.removeLast();

    // A fact that the checker computed inside the application can have asked for the
    // answer of the application, which
    // `reportFactThatNeedsExtensionApplicationInProgress` has then reported.
    //
    if (hasReportedExtensionApplication(context, application))
    {
        answer.reference = nullptr;
        answer.isBlockedByError = true;
    }
    return answer;
}

/// Decide whether the extension of `application`, an extension application that the
/// caller has put among those in progress, applies to the type of the application, and
/// return the answer without what says which computations in progress it depends on.
/// The other parameters are those of `answerExtensionApplication`.
///
AnswerOfExtensionApplication Checker::decideExtensionApplicationInProgress(
    const CheckContext& context,
    const ExtensionApplication& application,
    const Value* extendedType,
    ConstArrayView<const Value*> declaredArguments)
{
    // The extension applies when each of its constraints has a witness for the generic
    // arguments.
    //
    AnswerOfExtensionApplication answer;
    answer.application = application;
    const SpecializationOfGeneric specialization = specializeGenericAtArguments(
        context,
        cast<GenericDeclContent>(getReferenceFromInside(context, application.extension)),
        declaredArguments);
    switch (specialization.kind)
    {
    case SpecializationOfGeneric::Kind::Specialized:
        break;

    // A constraint that does not hold keeps the extension from applying. We give the
    // same answer for a constraint that only a statement which we do not read could
    // make hold. Such a statement is a `where` clause around the scope of `context`,
    // and `findUnreadStatementOfConformance` finds that clause for a proposition about
    // any nominal type, from that scope. A search that finds no witness asks that
    // function before it says that a type does not conform, so the answer that the
    // extension does not apply leads to a report that a term is not supported, and to
    // no report that a type does not conform.
    //
    case SpecializationOfGeneric::Kind::LacksWitness:
    case SpecializationOfGeneric::Kind::NotSupported:
        return answer;

    case SpecializationOfGeneric::Kind::BlockedByError:
        answer.isBlockedByError = true;
        return answer;
    }

    // The match lets a witness that the extended type holds agree with any witness, an
    // associated type through a witness parameter of the extension with any type, and a
    // stuck call with any compile-time value. The extension extends the type only when
    // its extended type, at the generic arguments and at the witnesses of the
    // reference, is the type itself.
    //
    const Value* extendedTypeAtReference =
        substituteArgumentsOfPath(context, extendedType, specialization.reference);
    if (extendedTypeAtReference != application.type)
        return answer;
    answer.reference = specialization.reference;
    return answer;
}

/// Append to `outWitnesses` the witnesses of the nominal type that the type `type`
/// refers to, in the order that the comment "One Witness for One Proposition" gives:
/// the reference to each stated conformance of the nominal type, and then each implied
/// witness. The list lacks a witness of a proposition that an earlier witness of the
/// list proves. Appends nothing for a type that is no nominal type.
///
/// Returns the number of the appended witnesses that are stated conformances of the
/// nominal type. The implied witnesses stand after them.
///
/// The function asks for the proposition of each stated conformance of the nominal
/// type, unless that proposition is being computed, because the bases of its interface
/// are what the nominal type conforms to by implication. The list can hold a witness
/// whose proposition is not known, as the list of `appendAbstractWitnessesOfType` can,
/// and it then lacks the implied witnesses through that witness.
///
/// The function sets `outIsBlockedByError` as `appendStatedWitnessesOfNominalType`
/// does, and the list then lacks the stated conformances of an extension and the
/// implied witnesses through them.
///
Index Checker::appendStatedAndImpliedWitnessesOfNominalType(
    const CheckContext& context,
    const Value* type,
    List<const Value*>& outWitnesses,
    bool& outIsBlockedByError)
{
    // We gather the stated conformances of the nominal type first, so that an implied
    // witness never stands for a proposition that one of them proves, and then walk the
    // bases of the interface of each gathered witness.
    //
    List<const Value*> statedWitnesses;
    appendStatedWitnessesOfNominalType(context, type, statedWitnesses, outIsBlockedByError);
    const Index indexOfFirstWitness = outWitnesses.getCount();
    GatheredWitnesses gathered{outWitnesses, indexOfFirstWitness};
    for (const Value* statedWitness : statedWitnesses)
        addWitnessUnlessPropositionIsProved(context, gathered, statedWitness);
    const Index countOfStatedWitnesses = outWitnesses.getCount() - indexOfFirstWitness;
    addWitnessesOfBasesOfInterfaces(context, gathered, indexOfFirstWitness);
    return countOfStatedWitnesses;
}

bool Checker::isPropositionOfWitnessNotKnownYet(const Value* witness)
{
    if (isPropositionOfWitnessBeingComputed(witness))
        return true;
    return m_witnessesWhosePropositionIsBeingSubstituted.contains(witness);
}

/// Is the analysis that computes the proposition of the witness `witness` running?
///
bool Checker::isPropositionOfWitnessBeingComputed(const Value* witness)
{
    // The fact of `Signature` states the proposition of a witness parameter and of a
    // conformance requirement, which an abstract witness or an implied witness refers
    // to, and the fact of `ConformanceTarget` states the proposition of a stated
    // conformance of a nominal type, as `getPropositionOfWitness` reads them.
    //
    AnalysisKey key;
    key.binding = getBindingOfPath(witness);
    key.analysis = Analysis::Signature;
    if (key.binding->content->contentClass == DeclContentClass::Conformance)
        key.analysis = Analysis::ConformanceTarget;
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
    WitnessSearch search;
    search.nameOfMember = name;
    List<const Value*> witnesses;
    appendAbstractWitnessesOfType(context, type, search, witnesses);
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
            keepNoAnswerOfExtensionApplicationInProgress();
            if (!witnessBeingComputed)
                witnessBeingComputed = witness;
            continue;
        }

        // A diagnostic has reported a witness whose proposition is the error value. We
        // do not know which interface such a witness is about, so it gives no member.
        //
        const Value* proposition = getPropositionOfWitness(context, witness);
        if (isErrorValue(proposition))
        {
            hasWitnessWithError = true;
            continue;
        }

        // Any other proposition of a witness is a conformance proposition, and a term
        // reaches the requirements of its interface through the witness.
        //
        const Scope* requirements =
            getScopeOfRequirementsOfProposition(cast<ConformanceProposition>(proposition));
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

const Scope* getScopeOfRequirementsOfProposition(ValueRef<ConformanceProposition> proposition)
{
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
    if (binding->content->contentClass != DeclContentClass::Conformance)
    {
        // The type of a reference through another witness is a substitution, which
        // can ask for the witnesses of a type. `findKnownPropositionOfWitness` reads
        // this list, so that such a request does not ask for this proposition again.
        //
        m_witnessesWhosePropositionIsBeingSubstituted.add(witness);
        const Value* proposition = getTypeOfReference(context, witness);
        m_witnessesWhosePropositionIsBeingSubstituted.removeLast();
        return proposition;
    }

    SLANG_ASSERT(binding->content->contentClass == DeclContentClass::Conformance);
    const Value* proposition = requireFact(context.run, Analysis::ConformanceTarget, binding).value;

    // The fact states the proposition for the code of the stating declaration, in which
    // each generic parameter that the stating declaration can name stands for itself.
    // The path to the conformance from inside the stating declaration gives each of
    // those parameters itself as its generic argument, so the proposition at that path
    // is the fact as it stands. We do not substitute then, because a substitution asks
    // the requirement reducer about each implied witness in the proposition, and that
    // request can be for the very fact whose computation asks for this proposition. It
    // is so for `struct S<T> : K, J<V<S<T>>>`, when `V` takes a witness that `S<T>`
    // conforms to a base of `K`: the fact about that base looks at the proposition of
    // the second conformance, which holds the implied witness that the fact is.
    //
    if (witness == getReferenceFromInside(context, binding))
        return proposition;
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

/// Is `value` the implied witness that is the reference to the requirement of
/// `requirement` through the witness `witness`?
///
static bool isImpliedWitnessOfRequirementThroughWitness(
    const Value* value,
    const DeclBinding* requirement,
    const Value* witness)
{
    if (!isImpliedWitness(value))
        return false;
    if (getBindingOfPath(value) != requirement)
        return false;
    return getBaseOfPath(value) == witness;
}

const Value* Checker::getRequirementThroughConformance(
    const CheckContext& context,
    const Value* witnessOfConformance,
    const DeclBinding* requirement)
{
    // The fact of `Satisfaction` states what the nominal type provides in terms of the
    // generic parameters that the stating declaration can name, and the path to the
    // stated conformance of the nominal type gives those parameters their arguments.
    // The witness of the conformance in the same terms names the fact.
    //
    const Value* pathToStatedConformance = getPathToStatedConformance(witnessOfConformance);
    const Value* witnessFromInside =
        getWitnessFromInsideStatingDeclaration(context, witnessOfConformance);
    const Value* satisfier = requireSatisfaction(context, witnessFromInside, requirement);

    const Value* requirementThroughConformance = nullptr;
    if (isImpliedWitnessOfRequirementThroughWitness(satisfier, requirement, witnessFromInside))
    {
        // The fact about the conformance requirement of a base to which the nominal
        // type has no stated conformance can be the implied witness that it introduces:
        // the reference to the requirement of its key through the witness of its key.
        // An implied witness is no reference to a declaration that the nominal type
        // provides, so the fact at the generic arguments of the path is the reference
        // through `witnessOfConformance`. A substitution into the fact would ask for
        // this very reduction again.
        //
        requirementThroughConformance =
            m_values.getDynamicMemberRef(witnessOfConformance, requirement);
    }
    else
    {
        // What the nominal type provides can name a requirement through another
        // conformance, and the substitution then begins the reduction of that one
        // before this one ends. The reductions in progress are therefore a chain in
        // which each needs the next, and `beginReduction` refuses one that would
        // make the chain endless.
        //
        const Reduction reduction{witnessOfConformance, requirement};
        if (!beginReduction(context, reduction))
            return m_values.getErrorValue();
        requirementThroughConformance =
            substituteArgumentsOfPath(context, satisfier, pathToStatedConformance);
        m_reductionsInProgress.removeLast();
    }

    // What a conformance requirement is through the conformance is a witness, and the
    // values of the compile hold the first witness of each proposition. The fact holds
    // the first witness for the code of the stating declaration. At other generic
    // arguments, an earlier witness of a nominal type can prove the same proposition,
    // as the comment "One Witness for One Proposition" describes, so we look for the
    // first witness again there. The witness from inside the stating declaration is the
    // one of the path itself when the path states the generic parameters that the
    // stating declaration can name as their own arguments, and the fact needs no second
    // search then.
    //
    if (requirement->content->contentClass != DeclContentClass::ConformanceRequirement)
        return requirementThroughConformance;
    if (witnessOfConformance == witnessFromInside)
        return requirementThroughConformance;
    return findFirstWitnessOfNominalTypeInPlaceOf(context, requirementThroughConformance);
}

/// Get the witness that the values of the compile use in place of `witness`, which a
/// substitution has given: the first witness of the proposition that `witness`
/// proves, when `witness` is a path to a conformance of a nominal type or an implied
/// witness. Returns `witness` itself in every other case: for the error value, for
/// an abstract witness, whose first witness the substitution has found already, and
/// for a witness whose proposition is not known.
///
const Value* Checker::findFirstWitnessOfNominalTypeInPlaceOf(
    const CheckContext& context,
    const Value* witness)
{
    if (isErrorValue(witness))
        return witness;
    if (isAbstractWitness(witness))
        return witness;

    // The search asks for the proposition of each stated conformance of the nominal
    // type, and the substitution that states such a proposition can meet this very
    // witness again, as it does for `struct S<T> : K, J<V<S<T>>>` when `V` takes a
    // witness that `S<T>` conforms to a base of `K`. The search for the first witness
    // of that witness is then in progress, and its result does not depend on which
    // witness the proposition of another conformance holds in that place, so we let the
    // witness stand.
    //
    if (m_witnessesWhoseFirstWitnessIsBeingFound.contains(witness))
    {
        keepNoAnswerOfExtensionApplicationInProgress();
        return witness;
    }
    const Value* proposition = findKnownPropositionOfWitness(context, witness);
    if (!proposition)
        return witness;
    m_witnessesWhoseFirstWitnessIsBeingFound.add(witness);
    const Value* firstWitness = findWitnessDisregardingUnreadWhereClauses(context, proposition);
    m_witnessesWhoseFirstWitnessIsBeingFound.removeLast();

    // The search finds `witness` when it finds no earlier witness of the
    // proposition. It can pass over `witness`, when the proposition of a conformance
    // on the way to it is being computed, and `witness` then stands.
    //
    if (!firstWitness)
        return witness;
    return firstWitness;
}

/// Get `witness`, a path to a conformance of a nominal type or an implied witness, in
/// terms of the generic parameters that the stating declaration can name: the reference
/// to the conformance from inside the stating declaration, or the implied witness with
/// that reference as its root.
///
const Value* Checker::getWitnessFromInsideStatingDeclaration(
    const CheckContext& context,
    const Value* witness)
{
    if (!isImpliedWitness(witness))
        return getReferenceFromInside(context, getBindingOfPath(witness));
    return m_values.getDynamicMemberRef(
        getWitnessFromInsideStatingDeclaration(context, getBaseOfPath(witness)),
        getBindingOfPath(witness));
}

/// Get the range at which a report about the reduction `reduction` points: the base
/// that states the conformance at the root of the witness of the reduction.
///
static SourceRange getRangeToReportReduction(const Reduction& reduction)
{
    return getRangeToReport(
        getBindingOfPath(getPathToStatedConformance(reduction.witnessOfConformance)));
}

/// Has a diagnostic that stands for the run of `context`, in the sense of
/// `hasReportedExtensionApplication`, reported `reduction` as a reduction without a
/// result?
///
bool Checker::hasReportedReductionWithoutResult(
    const CheckContext& context,
    const Reduction& reduction) const
{
    for (const UniverseContents* universe = context.run->contentsOfCurrentUniverse; universe;
         universe = universe->outer)
    {
        if (universe->reportedReductionsWithoutResult.contains(reduction))
            return true;
    }
    return m_reductionsWithoutResult.contains(reduction);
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
    if (hasReportedReductionWithoutResult(context, reduction))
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
        context.run->contentsOfCurrentUniverse->reportedReductionsWithoutResult.add(reduction);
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
                .decl = getRangeToReportReduction(firstReduction)});
        context.run->contentsOfCurrentUniverse->reportedReductionsWithoutResult.add(reduction);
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
        .decl = getRangeToReportReduction(reduction)};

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
                .dependent = getRangeToReportReduction(dependent)});
        }
    }
    diagnose(context, diagnostic);
}

const Value* Checker::findWitness(const CheckContext& context, const Value* proposition)
{
    if (const Value* witness = findWitnessDisregardingUnreadWhereClauses(context, proposition))
        return witness;

    // A `where` clause whose subject we do not read could state the proposition,
    // and a diagnostic has reported the clause.
    //
    const Value* conformingType = getConformingTypeOfConformanceProposition(proposition);
    if (couldUnreadWhereClauseBeAboutType(context, conformingType))
        return m_values.getErrorValue();
    return nullptr;
}

/// Find the first witness of `proposition`, a conformance proposition whose operands
/// have no error, as `findWitness` does, with one difference: the function does not
/// give the error value for a proposition that a `where` clause with a subject that
/// the checker does not read could state. The witnesses that it searches are those
/// that the documentation of `findWitness` lists: the ones of the statements that the
/// checker reads, and the implied witnesses of a nominal type.
///
/// Returns null when none of those witnesses proves the proposition. Returns the error
/// value when none does and one of the following holds:
///
/// - A constraint or a base has an error.
/// - A diagnostic has reported what keeps the search from telling whether an extension
///   applies to the conforming type.
/// - The proposition of a constraint or of a base is being computed and asks for this
///   witness, which the function reports.
///
const Value* Checker::findWitnessDisregardingUnreadWhereClauses(
    const CheckContext& context,
    const Value* proposition)
{
    SLANG_ASSERT(isValueOfClass(proposition, ValueClass::ConformanceProposition));
    SLANG_ASSERT(InterfaceDeclContent::contains(getInterfaceOfConformanceProposition(proposition)));
    const Value* conformingType = getConformingTypeOfConformanceProposition(proposition);
    SLANG_ASSERT(!doesValueHaveError(conformingType));

    // A type conforms to the interfaces that a statement which we read gives it, to
    // each base of an interface that it conforms to, and to no other. A nominal type
    // conforms to the interface of each of its conformances. A generic type
    // parameter conforms to the interface of each of its constraints, an associated
    // type through an abstract witness to the interface of each of its bases and of
    // each `where` clause about it, and the conforming type of an interface to that
    // interface. Each of those conformances has a witness, and the witness of the
    // proposition is the first one whose proposition is that very proposition. Two
    // propositions are the same value when they state the same thing, because the
    // table of values holds one value for each structure.
    //
    WitnessSearch search;
    search.interfaceOfProposition =
        getContentOfPath(getInterfaceOfConformanceProposition(proposition));
    List<const Value*> witnesses;
    bool isBlockedByErrorOfExtension = false;
    appendWitnessesOfType(context, conformingType, search, witnesses, isBlockedByErrorOfExtension);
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
            keepNoAnswerOfExtensionApplicationInProgress();
            if (!witnessBeingComputed)
                witnessBeingComputed = witness;
            continue;
        }

        const Value* propositionOfWitness = getPropositionOfWitness(context, witness);
        if (propositionOfWitness == proposition)
            return witness;
        if (isErrorValue(propositionOfWitness))
            hasWitnessWithError = true;
    }

    // A nominal type also conforms to each base of an interface that it conforms to, by
    // an implied witness. We gather its implied witnesses only now, when no stated
    // conformance of the nominal type proves the proposition. Gathering them asks for
    // the proposition of every stated conformance of the nominal type. The loop above
    // has asked for each of those by now, and a search that ends at an earlier
    // conformance never has to.
    //
    List<const Value*> witnessesOfNominalType;
    const Index countOfStatedWitnesses = appendStatedAndImpliedWitnessesOfNominalType(
        context,
        conformingType,
        witnessesOfNominalType,
        isBlockedByErrorOfExtension);
    Index indexOfFirstWitnessBeingComputed = -1;
    for (Index i = 0; i < witnessesOfNominalType.getCount(); i++)
    {
        // The walk that gathers the witnesses passes over the bases of a witness
        // whose proposition is being computed, so the list lacks the implied
        // witnesses through such a witness.
        //
        const Value* witness = witnessesOfNominalType[i];
        if (isPropositionOfWitnessBeingComputed(witness))
        {
            keepNoAnswerOfExtensionApplicationInProgress();
            if (indexOfFirstWitnessBeingComputed == -1)
                indexOfFirstWitnessBeingComputed = i;
            if (!witnessBeingComputed)
                witnessBeingComputed = witness;
            continue;
        }

        // The loop above has looked at the stated conformances of the nominal type. A
        // substitution that is stating the proposition of an implied witness is what
        // asks for this search, and that witness cannot be its answer.
        //
        if (i < countOfStatedWitnesses)
            continue;
        if (m_witnessesWhosePropositionIsBeingSubstituted.contains(witness))
        {
            keepNoAnswerOfExtensionApplicationInProgress();
            continue;
        }
        const Value* propositionOfWitness = getPropositionOfWitness(context, witness);
        if (isErrorValue(propositionOfWitness))
            hasWitnessWithError = true;
        if (propositionOfWitness != proposition)
            continue;

        // This implied witness is the first witness of the proposition unless the
        // walk would have gathered another one before it. Only a witness whose
        // proposition is being computed keeps the walk from gathering witnesses, so
        // without one this witness is the first.
        //
        if (indexOfFirstWitnessBeingComputed == -1)
            return witness;

        // The walk passes over the bases of a witness whose proposition is being
        // computed, so the witness that implies this one is no such witness.
        //
        const Index indexOfWitnessThatImplies =
            witnessesOfNominalType.indexOf(getBaseOfPath(witness));
        SLANG_ASSERT(indexOfWitnessThatImplies != -1);
        SLANG_ASSERT(indexOfWitnessThatImplies != indexOfFirstWitnessBeingComputed);

        // The walk gathers the witnesses through one witness before those through a
        // later one. A witness whose proposition is being computed, and that stands
        // after the witness which implies this one, could therefore imply only a later
        // witness of the proposition.
        //
        if (indexOfFirstWitnessBeingComputed > indexOfWitnessThatImplies)
            return witness;

        // A witness whose proposition is being computed, and that stands before the
        // witness which implies this one, could imply an earlier witness of the
        // proposition. The proposition that is being computed then depends on which of
        // the two is the first, and so on itself, and the request for it reports the
        // cycle.
        //
        getPropositionOfWitness(context, witnessesOfNominalType[indexOfFirstWitnessBeingComputed]);
        return m_values.getErrorValue();
    }

    // A base or a constraint with an error could name the interface of the proposition,
    // and a diagnostic has reported it. An extension of which we cannot tell whether it
    // applies to the conforming type could state the proposition, and a diagnostic has
    // reported why we cannot tell.
    //
    if (hasWitnessWithError)
        return m_values.getErrorValue();
    if (isBlockedByErrorOfExtension)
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
/// The checker reads the bases of a nominal type declaration, of an extension, of an
/// interface and of an associated type, and the constraints of a generic declaration
/// that have a witness parameter. When `findWitness` finds no witness among those, the
/// proposition can still hold by a statement of another form, and the checker then
/// cannot say that the conforming type does not conform.
///
const char* Checker::findUnreadStatementOfConformance(
    const CheckContext& context,
    const Value* proposition)
{
    const Value* conformingType = getConformingTypeOfConformanceProposition(proposition);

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
    return nullptr;
}

/// Is `generic` the reference to a generic declaration from the code inside it, and are
/// `declaredArguments`, which hold one generic argument for each declared parameter of
/// the declaration, those parameters themselves?
///
bool Checker::areArgumentsOwnDeclaredParamsOfGeneric(
    const CheckContext& context,
    const Value* generic,
    ConstArrayView<const Value*> declaredArguments)
{
    const DeclBinding* bindingOfGeneric = getBindingOfPath(generic);
    if (generic != getReferenceFromInside(context, bindingOfGeneric))
        return false;
    const ConstArrayView<const DeclBinding*> declaredParameters =
        getDeclaredParamsOfGeneric(bindingOfGeneric->content);
    for (Index i = 0; i < declaredParameters.getCount(); i++)
    {
        if (declaredArguments[i] != m_values.getDirectDeclRef(declaredParameters[i]))
            return false;
    }
    return true;
}

/// Specialize the generic declaration of `bindingOfGeneric` at its own declared
/// parameters, for the code inside the declaration: the result holds the self reference
/// of the declaration, in which each witness parameter is its own argument, unless a
/// constraint of the declaration has an error.
///
SpecializationOfGeneric Checker::specializeGenericAtOwnDeclaredParams(
    const CheckContext& context,
    const DeclBinding* bindingOfGeneric)
{
    // As for any other arguments, a constraint with an error keeps us from telling
    // whether the constraints hold. That covers a constraint whose proposition is being
    // computed: the self reference would make the proposition mention its own witness
    // parameter, and the request reports that the constraint depends on itself.
    //
    const DeclContent* genericContent = bindingOfGeneric->content;
    const ConstArrayView<const DeclBinding*> parameters = genericContent->parameterScope->bindings;
    const Index declaredParameterCount = getDeclaredParamsOfGeneric(genericContent).getCount();
    SpecializationOfGeneric specialization;
    for (Index i = declaredParameterCount; i < parameters.getCount(); i++)
    {
        const Value* constraint =
            requireFact(context.run, Analysis::Signature, parameters[i]).value;
        if (isErrorValue(constraint))
        {
            specialization.kind = SpecializationOfGeneric::Kind::BlockedByError;
            return specialization;
        }
    }
    specialization.kind = SpecializationOfGeneric::Kind::Specialized;
    specialization.reference = getSelfReference(context, bindingOfGeneric);
    return specialization;
}

SpecializationOfGeneric Checker::specializeGenericAtArguments(
    const CheckContext& context,
    DeclRef<GenericDeclContent> generic,
    ConstArrayView<const Value*> declaredArguments)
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
    SLANG_ASSERT(declaredArguments.getCount() == declaredParameterCount);

    // Inside a generic declaration, the declaration at its own declared parameters is
    // its self reference, in which each witness parameter is its own argument: the
    // constraints of the declaration hold there by the witness parameters themselves.
    // The search below could find another witness for one of them, as it does for a
    // constraint that the declaration states twice, or that another of its constraints
    // implies. The code of the declaration would then have two references to the
    // declaration at the same generic arguments, and two types for its own type.
    //
    if (areArgumentsOwnDeclaredParamsOfGeneric(context, generic, declaredArguments))
        return specializeGenericAtOwnDeclaredParams(context, getBindingOfPath(generic));

    List<const Value*> arguments;
    List<bool> hasArgument;
    for (const Value* declaredArgument : declaredArguments)
    {
        arguments.add(declaredArgument);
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
            if (isErrorValue(constraint))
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
            // name an associated type of a type parameter, and the nominal type that is
            // the argument of that parameter can lack the associated type. A
            // diagnostic has reported that, and we cannot tell whether the
            // constraint holds.
            //
            if (isErrorValue(proposition))
            {
                specialization.kind = SpecializationOfGeneric::Kind::BlockedByError;
                return specialization;
            }

            // A declared parameter can be its own generic argument, as each parameter
            // is that the callee term of a call leaves to be inferred. A constraint
            // that mentions a generic parameter of the declaration, and that says at
            // the arguments what it says in the declaration, is about such parameters
            // alone, and about witness parameters that are their own arguments. Those
            // parameters stand for any arguments there, so the constraint holds by its
            // own witness parameter, as it does inside the declaration. A search from
            // the scope of `context` finds that witness only for code inside the
            // declaration.
            //
            if (proposition == constraint)
            {
                if (doesValueMentionAnyBinding(constraint, parameters))
                {
                    hasArgument[i] = true;
                    countOfWitnessesToFind--;
                    continue;
                }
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
            if (isErrorValue(witness))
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

void Checker::reportFunctionOfInterfaceNamedInsideInterface(
    const CheckContext& context,
    SourceRange range)
{
    diagnoseNotSupportedYet(
        context,
        "a use of a function of an interface by its name inside the interface",
        range);
}

} // namespace SlangRemastered
