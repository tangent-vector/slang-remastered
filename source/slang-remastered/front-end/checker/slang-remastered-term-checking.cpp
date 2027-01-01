// slang-remastered-term-checking.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"
#include "slang-remastered/front-end/checker/slang-remastered-lookup.h"

//
// # Checking Terms
//
// This file implements the part of the checker that finds the type that a term names.
// The grammar has one syntax for expressions and for types, so a term that must name a
// type can be a term of any form. The checker does not check such a term as it checks
// an expression, with `prepareTerm`. It evaluates the term, by the rules of this file.
//
// A *static value* is a value that the front end knows without running the program: a
// type, a module, or a reference to a declaration. The name has nothing to do with the
// modifier `static`. The checker finds the static value of a name, of a member of a
// module or of a type, of a tuple, of a function type, and of a subscript term
// whose base is a type, which is an array type. The work has three parts:
//
// - `evaluateStaticTerm` finds the static value that a term denotes. It looks up each
//   name, and builds the reference to the declaration that the name finds. Two kinds
//   of name get their meaning before the lookup, because no declaration around the
//   term gives it: `findTypeThatNameThisDenotes` gives the name `This` the type of
//   the declaration around the term, and `findRequirementOfBaseThatNameDenotes`
//   gives a name inside an interface the requirement of a base of the interface.
// - `getReferenceFromInside`, `getReferenceToMember` and `normalizeReference` build
//   that reference in its one normal form, so that two terms that name one declaration
//   give one value.
// - `checkTypeTerm` tests that the value is a proper type, and reports what the term
//   denotes when it is not.
//
// Each of these functions returns the error value for a term that has an error, after
// it has reported the error, and reports nothing about a term whose part is the error
// value. One mistake in the source text therefore gives one diagnostic.
//
// A term with generic arguments, as in `Box<Int>`, denotes what a generic declaration
// wraps, at those arguments. `specializeStaticValue` builds the reference for a term
// that names one declaration, once `checkFitOfGenericArguments` has said that the
// checker takes the arguments for the declaration. The reference also states a
// witness for each constraint of the declaration, which `specializeGenericAtArguments`
// finds, and the term has an error when a constraint does not hold for the arguments.
// Code inside a generic declaration reaches the declaration at its own generic
// parameters, without stating arguments: `getSelfReference` builds that reference, so
// a member `x` of `struct Box<T>` is `Box<T>.x` for the code of the struct. Other code
// reaches the member as `Box<Int>.x`, and `getTypeOfReference` gives its type there:
// the type of `x` with `Int` substituted for `T`.
//
// The type `T[N]`, of the arrays of `N` elements of the type `T`, is the struct
// `Array` of the core module at the generic arguments `T` and `N`.
// `getArrayTypeOfSubscriptTerm` builds that reference from a subscript term whose
// base denotes a static value, for a type term and for an expression alike.
//
// A generic type parameter has the requirements of the interface of each of its
// constraints as its members: the constraint that it states after its name, and each
// `where` clause about it. A term reaches them through the witness parameter of the
// constraint. An associated type through a witness has the requirements of the
// interface of each of its bases as its members in the same way, and a term reaches
// them through the conformance requirement of the base. The conforming type of an
// interface has the requirements of the interface, through the self witness. Each of
// those types also has the requirements of the bases of those interfaces, through
// the conformance requirement of the base. `getReferenceToMember` builds the
// reference to a requirement through such a witness, and `getTypeOfReference` gives
// its type at the arguments that the proposition of the witness states. A name
// inside an interface that finds a requirement of the interface reaches it through
// the self witness of the interface, and `evaluateNameWithoutGenericArguments`
// builds that reference.
//

namespace SlangRemastered
{

namespace
{

/// Is `term` of a class with which no type is written, whatever the parts of the term
/// are?
///
/// A subscript term and a postfix operator term are of no such class: an array type
/// and an optional type are written with them.
///
bool isExpressionTerm(const CSTTerm* term)
{
    switch (term->nodeClass)
    {
    case CSTNodeClass::LiteralTerm:
    case CSTNodeClass::KeywordTerm:
    case CSTNodeClass::CallTerm:
    case CSTNodeClass::TryTerm:
    case CSTNodeClass::ThrowTerm:
    case CSTNodeClass::PrefixOperatorTerm:
    case CSTNodeClass::InfixTerm:
    case CSTNodeClass::ConditionalTerm:
    case CSTNodeClass::LambdaTerm:
        return true;
    default:
        return false;
    }
}

} // namespace

/// Find the interface whose bases could require a member with the name `name`, for a
/// term whose names are looked up from `scope`: the content of the innermost
/// interface whose member scope lies around the term, when neither that member scope
/// nor a scope between it and the term holds a declaration with the name. Returns
/// null when no interface lies around the term in that way.
///
/// The scope of the generic parameters of a generic interface is outside its body.
/// The bases, the constraints and the `where` clauses of the interface are looked up
/// from that scope, and none of them can name a member of the interface.
///
static const DeclContent* findInterfaceWhoseBasesCouldRequireName(
    const Scope* scope,
    UnownedStringSlice name)
{
    for (; scope; scope = scope->parent)
    {
        // A declaration with the name that stands nearer to the term than the bases
        // of the interface is what the name means, and the lookup finds it.
        //
        if (findBindingsWithName(*scope, name).getCount() != 0)
            return nullptr;
        const DeclContent* owner = scope->owner;
        if (owner->contentClass != DeclContentClass::Interface)
            continue;
        if (scope == owner->memberScope)
            return owner;
    }
    return nullptr;
}

const DeclContent* findDeclarationThatGivesNameThisItsMeaning(
    const Scope* scope,
    UnownedStringSlice name)
{
    if (name != UnownedStringSlice("This"))
        return nullptr;

    // We walk outward to the member scope of the innermost nominal type
    // declaration, interface or extension, which is what gives the name its meaning.
    // A declaration with
    // the name `This` that stands in a scope on the way, or in that member scope, is
    // nearer to the term than that meaning, so the name means the declaration with
    // the name, and the lookup finds it.
    //
    for (; scope; scope = scope->parent)
    {
        if (findBindingsWithName(*scope, name).getCount() != 0)
            return nullptr;
        const DeclContent* owner = scope->owner;
        if (scope != owner->memberScope)
            continue;
        if (isSameOrContainedClass(owner->contentClass, DeclContentClass::NominalType))
            return owner;
        switch (owner->contentClass)
        {
        case DeclContentClass::Interface:
        case DeclContentClass::Extension:
            return owner;

        // Every other declaration with a member scope gives the name no meaning: a
        // module, and a property or a subscript, whose member scope holds its
        // accessors. The walk goes on to the scopes around such a declaration.
        //
        default:
            break;
        }
    }
    return nullptr;
}

const Value* Checker::findTypeThatNameThisDenotes(
    const CheckContext& context,
    UnownedStringSlice name)
{
    const DeclContent* declaration =
        findDeclarationThatGivesNameThisItsMeaning(context.scope, name);
    if (!declaration)
        return nullptr;

    // The code of a nominal type declaration works on instances of the type that the
    // declaration declares, which is the self reference of the declaration.
    //
    if (isSameOrContainedClass(declaration->contentClass, DeclContentClass::NominalType))
        return getSelfReference(context, declaration->binding);
    switch (declaration->contentClass)
    {
    // The declarations of an interface are about the type that conforms to the
    // interface.
    //
    case DeclContentClass::Interface:
        return getReferenceFromInside(context, getConformingTypeParamOfInterface(declaration));

    // The code of an extension works on instances of the type that the extension
    // extends. The fact is the error value for an extended type that a diagnostic has
    // reported.
    //
    case DeclContentClass::Extension:
        return requireFact(context.run, Analysis::ExtendedType, declaration->binding).value;

    default:
        SLANG_UNEXPECTED("a declaration that gives the name `This` no meaning");
    }
}

MembersThroughWitness Checker::findRequirementsOfBasesWithName(
    const CheckContext& context,
    UnownedStringSlice name)
{
    // An interface has the requirements of its bases as well, and a declaration of
    // the interface names one of them by its name alone, as it names a requirement
    // of the interface itself. The lookup of a name walks the scopes, and the
    // requirements of a base stand in no scope around the term. They are the
    // members that the conforming type of the interface has through its witnesses:
    // the self witness of the interface, and the conformance requirement of each
    // base through it.
    //
    const DeclContent* interfaceContent =
        findInterfaceWhoseBasesCouldRequireName(context.scope, name);
    if (!interfaceContent)
        return MembersThroughWitness();
    const Value* conformingType =
        getReferenceFromInside(context, getConformingTypeParamOfInterface(interfaceContent));
    return findMembersThroughWitnesses(context, conformingType, name);
}

const Value* Checker::findRequirementOfBaseThatNameDenotes(
    const CheckContext& context,
    UnownedStringSlice name,
    SourceRange range)
{
    const MembersThroughWitness requirements = findRequirementsOfBasesWithName(context, name);
    switch (requirements.kind)
    {
    case MembersThroughWitness::Kind::None:
        return nullptr;

    // A diagnostic has reported the witness that could give the requirement.
    //
    case MembersThroughWitness::Kind::BlockedByError:
        return m_values.getErrorValue();

    case MembersThroughWitness::Kind::RequiredThroughTwoWitnesses:
        diagnoseNotSupportedYet(
            context,
            "a member name that two of the interfaces that a type conforms to each require",
            range);
        return m_values.getErrorValue();

    case MembersThroughWitness::Kind::Found:
        break;
    }

    // Only a call, with its arguments, can choose among several requirements with
    // one name, and we do not check a call of a requirement inside an interface yet.
    //
    if (requirements.members.getCount() > 1)
    {
        diagnoseNotSupportedYet(
            context,
            "a name inside an interface that several members of the interface have",
            range);
        return m_values.getErrorValue();
    }
    if (!doesCheckerJudgeRequirement(requirements.members[0]))
    {
        reportRequirementThatCheckerDoesNotJudge(context, range);
        return m_values.getErrorValue();
    }
    return getReferenceToMember(context, requirements.witness, requirements.members[0]);
}

bool doesGenericParameterStateDefaultValue(const CSTNode* parameter)
{
    if (auto typeParameter = as<CSTGenericTypeParameter>(parameter))
        return typeParameter->defaultValue != nullptr;
    if (auto valueParameter = as<CSTGenericValueParameter>(parameter))
        return valueParameter->defaultValue != nullptr;
    return false;
}

FitOfGenericArgumentCount getFitOfGenericArgumentCount(
    const DeclBinding* generic,
    Index argumentCount)
{
    // The source text writes an argument for each parameter that the generic
    // parameters clause declares, and none for a witness parameter.
    //
    SLANG_ASSERT(generic->content->contentClass == DeclContentClass::Generic);
    const ConstArrayView<const DeclBinding*> parameters =
        getDeclaredParamsOfGeneric(generic->content);

    // A pack parameter can have any number of arguments, so a declaration that has one
    // allows every count that leaves an argument for each of its other parameters that
    // needs one. We do not work out which of those arguments stands for a default
    // value: the checker takes no arguments for such a declaration yet.
    //
    Index packParameterCount = 0;
    Index countOfParametersThatNeedArgument = 0;
    for (const DeclBinding* parameter : parameters)
    {
        if (as<CSTGenericPackParameter>(parameter->syntaxNode))
            packParameterCount++;
        else if (!doesGenericParameterStateDefaultValue(parameter->syntaxNode))
            countOfParametersThatNeedArgument++;
    }
    if (packParameterCount != 0)
    {
        if (argumentCount >= countOfParametersThatNeedArgument)
            return FitOfGenericArgumentCount::Fits;
        return FitOfGenericArgumentCount::WrongCount;
    }

    // Without a pack parameter, the arguments stand for the parameters in their
    // order. Arguments that end before the parameters do are in a number that the
    // declaration takes when each parameter that is left has a default value.
    //
    const Index parameterCount = parameters.getCount();
    if (argumentCount == parameterCount)
        return FitOfGenericArgumentCount::Fits;
    if (argumentCount > parameterCount)
        return FitOfGenericArgumentCount::WrongCount;
    for (Index i = argumentCount; i < parameterCount; i++)
    {
        if (!doesGenericParameterStateDefaultValue(parameters[i]->syntaxNode))
            return FitOfGenericArgumentCount::WrongCount;
    }
    return FitOfGenericArgumentCount::LeavesParameterToDefaultValue;
}

ObstacleToGenericArguments getObstacleToGenericArgumentsFor(const DeclBinding* generic)
{
    // We take an argument for a type parameter and for a value parameter, and none
    // for a pack parameter yet. A declaration states a constraint either as a type
    // that a type parameter states after its name, or in a `where` clause with a
    // conformance proposition, and we read both. A `where` clause with any other
    // proposition has no witness parameter, and we do not read it yet.
    //
    SLANG_ASSERT(generic->content->contentClass == DeclContentClass::Generic);
    for (const DeclBinding* parameter : getDeclaredParamsOfGeneric(generic->content))
    {
        if (parameter->content->contentClass == DeclContentClass::GenericPackParam)
            return ObstacleToGenericArguments::HasPackParameter;
    }
    if (doesDeclarationStateWhereClauseWithoutWitnessParam(generic))
        return ObstacleToGenericArguments::HasWhereClauseWithoutWitnessParam;
    return ObstacleToGenericArguments::None;
}

bool doesCheckerTakeGenericArgumentsFor(const DeclBinding* generic)
{
    return getObstacleToGenericArgumentsFor(generic) == ObstacleToGenericArguments::None;
}

const Scope* getMemberScopeOfContainer(const Value* value)
{
    if (!isValueOfClass(value, ValueClass::Path))
        return nullptr;

    // A reference to a generic declaration is not a reference to what the generic
    // wraps, so it has no members before it is specialized.
    //
    const DeclContent* content = getContentOfPath(value);
    if (content->contentClass == DeclContentClass::Generic)
        return nullptr;

    // The member scope of a property or of a subscript holds its accessors, which no
    // name refers to.
    //
    if (!getDeclContentClassInfo(content->contentClass).hasNamedMembers)
        return nullptr;
    return content->memberScope;
}

void appendDescriptionOfValue(StringBuilder& builder, const Value* value)
{
    // A reference to a declaration is named by the kind of the declaration and its
    // name. A reference to a generic declaration is named as the generic that it is,
    // and not as what the generic wraps.
    //
    if (isValueOfClass(value, ValueClass::Path))
    {
        const DeclBinding* binding = getBindingOfPath(value);
        builder << getDeclContentClassInfo(getContentOfPath(value)->contentClass).description;
        if (binding->name.getLength() != 0)
            builder << " '" << binding->name << "'";
        return;
    }

    switch (value->level)
    {
    case 0:
        builder << "a value";
        return;
    case 1:
        builder << "the type '";
        appendValue(builder, value);
        builder << "'";
        return;
    default:
        builder << "a kind";
        return;
    }
}

const Value* Checker::checkTypeTerm(const CheckContext& context, const CSTTerm* term)
{
    const Value* value = evaluateStaticTerm(context, term);
    if (isProperType(value))
        return value;

    StringBuilder whatWeGot;
    appendDescriptionOfValue(whatWeGot, value);
    diagnose(
        context,
        Diagnostics::ExpectedAType{
            .whatWeGot = whatWeGot.produceString(),
            .expr = getRangeOfNode(*context.tree, term)});
    return m_values.getErrorValue();
}

/// Does `value` denote a proper type: a type that a variable can have?
///
/// The error value stands in for a proper type, as it does for anything else.
///
bool Checker::isProperType(const Value* value) const
{
    if (value == m_values.getErrorValue())
        return true;
    if (value->level != 1)
        return false;

    // A reference to a declaration is a proper type when the declaration is a type
    // that has values of its own. An interface has none, a generic declaration is not
    // a type before it is specialized, and a pack of types is several types. An
    // associated type is reached through a witness, and the path through the witness
    // has the content of the associated type. The conforming type of an interface
    // has values, and the name `This` denotes it inside the interface.
    //
    if (isValueOfClass(value, ValueClass::Path))
    {
        switch (getContentOfPath(value)->contentClass)
        {
        case DeclContentClass::Struct:
        case DeclContentClass::Enum:
        case DeclContentClass::AssociatedType:
        case DeclContentClass::GenericTypeParam:
        case DeclContentClass::ConformingTypeParam:
            return true;
        default:
            return false;
        }
    }

    // Any other type stores its classifier, which is the kind of proper types when the
    // type is one.
    //
    return getStoredClassifier(value) == m_values.getKindOfProperTypes();
}

/// Get the static value that `term` denotes.
///
/// Returns the error value when `term` denotes no static value that the checker can
/// find, and has then reported why, unless the parser already reported the term.
///
const Value* Checker::evaluateStaticTerm(const CheckContext& context, const CSTTerm* term)
{
    // A term that the source text lacks is an `ErrorTerm`: the class `Term` is
    // abstract, so the tree holds no missing node in the place of a term.
    //
    SLANG_ASSERT(!term->hasFlag(CSTNodeFlag::IsMissing));

    switch (term->nodeClass)
    {
    case CSTNodeClass::NameTerm:
        return evaluateNameTerm(context, static_cast<const CSTNameTerm*>(term));

    case CSTNodeClass::MemberTerm:
        return evaluateMemberTerm(context, static_cast<const CSTMemberTerm*>(term));

    case CSTNodeClass::ParenthesizedTerm:
        return evaluateStaticTerm(context, static_cast<const CSTParenthesizedTerm*>(term)->term);

    // A tuple of types is a tuple type, and `checkTypeTerm` reports an element that is
    // no proper type.
    //
    case CSTNodeClass::TupleTerm:
        {
            auto tuple = static_cast<const CSTTupleTerm*>(term);
            List<const Value*> elementTypes;
            for (Index i = 0; i < tuple->elements.getCount(); i++)
                elementTypes.add(checkTypeTerm(context, tuple->elements[i]));
            return m_values.getTupleType(
                makeConstArrayView(elementTypes.getBuffer(), elementTypes.getCount()));
        }

    case CSTNodeClass::FunctionTypeTerm:
        return evaluateFunctionTypeTerm(context, static_cast<const CSTFunctionTypeTerm*>(term));

    // A subscript term that stands where a static value is expected is an array
    // type, whose base is the type of the elements.
    //
    case CSTNodeClass::SubscriptTerm:
        {
            auto subscript = static_cast<const CSTSubscriptTerm*>(term);
            return getArrayTypeOfSubscriptTerm(
                context,
                subscript,
                evaluateStaticTerm(context, subscript->base));
        }

    // A passing mode belongs to a parameter, and the code that checks the type of a
    // parameter takes the mode off before it checks the type. A mode that arrives here
    // stands somewhere else. We report it, and go on with the type that it stands
    // before.
    //
    case CSTNodeClass::PassingModeTerm:
        {
            auto passingModeTerm = static_cast<const CSTPassingModeTerm*>(term);
            diagnose(
                context,
                Diagnostics::PassingModeNotAllowed{
                    .passingMode = getRangeOfToken(*context.tree, passingModeTerm->passingMode)});
            return evaluateStaticTerm(context, passingModeTerm->type);
        }

    // The parser has reported an erroneous term.
    //
    case CSTNodeClass::ErrorTerm:
        return m_values.getErrorValue();

    default:
        break;
    }

    // Every other term is an expression, or a form of type that needs a generic of the
    // core module that it does not declare yet: an optional, a pointer, a pack.
    //
    const SourceRange range = getRangeOfNode(*context.tree, term);
    if (isExpressionTerm(term))
    {
        diagnose(context, Diagnostics::ExpectedAType{.whatWeGot = "an expression", .expr = range});
        return m_values.getErrorValue();
    }
    diagnoseNotSupportedYet(context, "a type of this form", range);
    return m_values.getErrorValue();
}

/// Get the static value that the name `term` denotes.
///
const Value* Checker::evaluateNameTerm(const CheckContext& context, const CSTNameTerm* term)
{
    const Value* value = evaluateNameWithoutGenericArguments(context, term);
    if (!term->genericArguments)
        return value;
    return specializeStaticValue(
        context,
        value,
        term->genericArguments,
        getRangeOfNode(*context.tree, term));
}

/// Get the static value that the name of `term` denotes, without the generic arguments
/// that the term states after the name.
///
const Value* Checker::evaluateNameWithoutGenericArguments(
    const CheckContext& context,
    const CSTNameTerm* term)
{
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const UnownedStringSlice name = getSpellingOrEmpty(*context.tree, term->name);

    // Inside a struct, an enum, an interface or an extension, the name `This` denotes a
    // type, and no declaration gives the name that meaning, so the lookup does not find
    // it. The result is the error value for the name inside an extension whose extended
    // type a diagnostic has reported.
    //
    if (const Value* thisType = findTypeThatNameThisDenotes(context, name))
        return thisType;

    // Inside an interface, a name that no declaration up to the body of the
    // interface has can be a requirement of a base of the interface, which is
    // nearer to the term than a declaration around the interface.
    //
    if (const Value* requirement = findRequirementOfBaseThatNameDenotes(context, name, range))
        return requirement;
    const LookupResult result = lookUpName(context.scope, name);

    // A name inside an interface can find a requirement of the interface, as the
    // name of an associated type does in the type of a function of the interface.
    // What the name denotes depends on the type that conforms to the interface, so
    // the reference goes through the self witness of the interface, which stands for
    // the witness that the conforming type conforms to the interface. We build that
    // reference for a name that finds one requirement that the checker judges.
    //
    if (doesLookupResultHoldRequirement(result))
    {
        // Only a call, with its arguments, can choose among several requirements
        // with one name, and we do not check a call of a requirement inside its
        // interface yet.
        //
        const DeclBinding* requirement = result.items[0].binding;
        if (result.kind != LookupResultKind::OneItem)
        {
            diagnoseNotSupportedYet(
                context,
                "a name inside an interface that several members of the interface have",
                range);
            return m_values.getErrorValue();
        }
        if (!doesCheckerJudgeRequirement(requirement))
        {
            diagnoseNotSupportedYet(
                context,
                "a use, inside an interface, of a member of the interface that is neither a "
                "function without generic parameters nor an associated type without a `where` "
                "clause",
                range);
            return m_values.getErrorValue();
        }
        const DeclBinding* selfWitnessParam =
            getSelfWitnessParamOfInterface(requirement->scope->owner);
        return m_values.getDynamicMemberRef(
            getReferenceFromInside(context, selfWitnessParam),
            requirement);
    }

    switch (result.kind)
    {
    case LookupResultKind::NotFound:
        diagnose(context, Diagnostics::UndefinedIdentifier{.name = name, .location = range});
        return m_values.getErrorValue();

    case LookupResultKind::OneItem:
        return getReferenceFromInside(context, result.items[0].binding);

    // Several declarations have the name. Only a call, with its arguments, can choose
    // among overloaded declarations, and a term that is evaluated here is not the
    // callee of a call.
    //
    case LookupResultKind::OverloadSet:
    case LookupResultKind::Ambiguous:
        diagnose(context, Diagnostics::AmbiguousReference{.name = name, .location = range});
        return m_values.getErrorValue();
    }
    SLANG_UNREACHABLE("a lookup result has no kind");
}

/// Get the static value that the member access `term` denotes.
///
const Value* Checker::evaluateMemberTerm(const CheckContext& context, const CSTMemberTerm* term)
{
    const Value* value = evaluateMemberWithoutGenericArguments(context, term);
    if (!term->genericArguments)
        return value;
    return specializeStaticValue(
        context,
        value,
        term->genericArguments,
        getRangeOfNode(*context.tree, term));
}

/// Get the static value that the member access `term` denotes, without the generic
/// arguments that the term states after the name of the member.
///
const Value* Checker::evaluateMemberWithoutGenericArguments(
    const CheckContext& context,
    const CSTMemberTerm* term)
{
    const Value* base = evaluateStaticTerm(context, term->base);
    if (base == m_values.getErrorValue())
        return base;

    const SourceRange range = getRangeOfNode(*context.tree, term);

    // A member of a value of the program is a value of the program, and not a static
    // term.
    //
    if (base->level == 0)
    {
        diagnose(context, Diagnostics::ExpectedAType{.whatWeGot = "an expression", .expr = range});
        return m_values.getErrorValue();
    }

    // A diagnostic has reported a name that finds no member.
    //
    const UnownedStringSlice name = getSpellingOrEmpty(*context.tree, term->name);
    const MembersWithName membersWithName = findMembersWithName(context, base, name, range);
    const ConstArrayView<const DeclBinding*> members = membersWithName.members;
    if (members.getCount() == 0)
        return m_values.getErrorValue();

    // Only a call, with its arguments, can choose among several members with one
    // name, and a term that is evaluated here is not the callee of a call.
    //
    if (members.getCount() > 1)
    {
        diagnose(context, Diagnostics::AmbiguousReference{.name = name, .location = range});
        return m_values.getErrorValue();
    }

    // A member of an interface is a requirement, which a term cannot name through
    // the interface.
    //
    if (isReferenceToInterface(base))
    {
        reportMemberOfInterfaceWithoutWitness(context, range);
        return m_values.getErrorValue();
    }

    // Of the requirements that a term reaches through a witness, we handle those
    // that the checker judges.
    //
    if (membersWithName.witness && !doesCheckerJudgeRequirement(members[0]))
    {
        reportRequirementThatCheckerDoesNotJudge(context, range);
        return m_values.getErrorValue();
    }

    return getReferenceToMember(context, membersWithName.container, members[0]);
}

MembersWithName Checker::findMembersWithName(
    const CheckContext& context,
    const Value* typeOrModule,
    UnownedStringSlice name,
    SourceRange range)
{
    // A generic type parameter, an associated type and the conforming type of an
    // interface have no members of their own. Each has the requirements of the
    // interfaces that it conforms to, and a term reaches them through the witness of
    // that conformance, which then stands in the place of the container in the
    // reference to a member.
    //
    MembersWithName result;
    const MembersThroughWitness membersThroughWitness =
        findMembersThroughWitnesses(context, typeOrModule, name);
    switch (membersThroughWitness.kind)
    {
    // A diagnostic has reported the witness that could give the member.
    //
    case MembersThroughWitness::Kind::BlockedByError:
        return result;

    case MembersThroughWitness::Kind::RequiredThroughTwoWitnesses:
        diagnoseNotSupportedYet(
            context,
            "a member name that two of the interfaces that a type conforms to each require",
            range);
        return result;

    case MembersThroughWitness::Kind::Found:
        result.witness = membersThroughWitness.witness;
        result.container = membersThroughWitness.witness;
        result.members = membersThroughWitness.members;
        return result;

    case MembersThroughWitness::Kind::None:
        break;
    }

    // The other members that a name can find are the declarations in the member scope
    // of a module or of a type, and no other type has a member.
    //
    if (const Scope* memberScope = getMemberScopeOfContainer(typeOrModule))
    {
        result.container = typeOrModule;
        result.members = findBindingsWithName(*memberScope, name);
    }
    if (result.members.getCount() == 0)
    {
        // A `where` clause whose subject we do not read could give the type a
        // conformance to an interface that requires the member, and a diagnostic
        // has reported the clause.
        //
        if (couldUnreadWhereClauseBeAboutType(context.scope, typeOrModule))
            return result;

        StringBuilder textOfTypeOrModule;
        appendValue(textOfTypeOrModule, typeOrModule);
        diagnose(
            context,
            Diagnostics::NoMemberOfNameInType{
                .name = name,
                .type = textOfTypeOrModule.produceString(),
                .expr = range});
    }
    return result;
}

const Value* Checker::specializeStaticValue(
    const CheckContext& context,
    const Value* value,
    const CSTGenericArgumentsClause* clause,
    SourceRange range)
{
    if (value == m_values.getErrorValue())
        return value;

    // Only a generic declaration takes generic arguments.
    //
    const bool isGeneric = isValueOfClass(value, ValueClass::Path) &&
                           getContentOfPath(value)->contentClass == DeclContentClass::Generic;
    if (!isGeneric)
    {
        StringBuilder found;
        appendValue(found, value);
        diagnose(
            context,
            Diagnostics::ExpectedAGeneric{.found = found.produceString(), .expr = range});
        return m_values.getErrorValue();
    }

    // We ask whether the checker takes arguments for the declaration before we
    // evaluate them, so that a declaration for which it takes none gets that report
    // alone.
    //
    const DeclBinding* generic = getBindingOfPath(value);
    if (!checkFitOfGenericArguments(context, generic, clause->arguments.getCount(), range))
        return m_values.getErrorValue();

    List<const Value*> arguments;
    if (!evaluateGenericArguments(context, clause, arguments))
        return m_values.getErrorValue();
    const ConstArrayView<const Value*> argumentsOfClause =
        makeConstArrayView(arguments.getBuffer(), arguments.getCount());

    // Each declared parameter must accept its argument. A diagnostic has reported
    // what keeps us from telling whether a parameter does.
    //
    const GenericArgumentNotAccepted notAccepted =
        findFirstGenericArgumentNotAccepted(context, generic, argumentsOfClause);
    if (notAccepted.index != -1)
    {
        reportGenericArgumentNotAccepted(context, generic, clause, argumentsOfClause, notAccepted);
        return m_values.getErrorValue();
    }

    // The reference also states a witness for each constraint of the declaration,
    // which the source text does not write.
    //
    const SpecializationOfGeneric specialization =
        specializeGenericAtArguments(context, value, argumentsOfClause);
    switch (specialization.kind)
    {
    case SpecializationOfGeneric::Kind::Specialized:
        return normalizeReference(context, specialization.reference);

    case SpecializationOfGeneric::Kind::LacksWitness:
        reportUnmetConstraint(context, specialization.unmetConstraint, range);
        return m_values.getErrorValue();

    case SpecializationOfGeneric::Kind::BlockedByError:
        return m_values.getErrorValue();

    case SpecializationOfGeneric::Kind::NotSupported:
        diagnoseNotSupportedYet(context, specialization.unsupportedConstruct, range);
        return m_values.getErrorValue();
    }
    SLANG_UNREACHABLE("a specialization has no kind");
}

bool Checker::evaluateGenericArguments(
    const CheckContext& context,
    const CSTGenericArgumentsClause* clause,
    List<const Value*>& outArguments)
{
    bool hasEveryArgumentValue = true;
    const auto& argumentNodes = clause->arguments;
    for (Index i = 0; i < argumentNodes.getCount(); i++)
    {
        auto positional = as<CSTPositionalArgument>(argumentNodes[i]);
        SLANG_ASSERT(positional);
        const Value* value = evaluateGenericArgument(context, positional->value);
        if (doesTypeHaveError(value))
            hasEveryArgumentValue = false;
        outArguments.add(value);
    }
    return hasEveryArgumentValue;
}

/// Get the value of the generic argument `term`, as `evaluateGenericArguments`
/// describes it. Returns the error value for a term that a diagnostic has reported.
///
const Value* Checker::evaluateGenericArgument(const CheckContext& context, const CSTTerm* term)
{
    // Parentheses around an argument change nothing about what the argument denotes.
    //
    while (auto parenthesized = as<CSTParenthesizedTerm>(term))
        term = parenthesized->term;

    // A literal denotes no static value: it is an expression, whose value is a
    // constant. The only constant that a generic parameter accepts yet is an `Int`.
    //
    const SourceRange range = getRangeOfNode(*context.tree, term);
    if (auto literal = as<CSTLiteralTerm>(term))
    {
        const PreparedTerm prepared = prepareLiteralTerm(context, literal);
        if (prepared.kind == PreparedTerm::Kind::Error)
            return m_values.getErrorValue();
        if (isValueOfClass(prepared.value, ValueClass::IntValue))
            return prepared.value;
        diagnoseNotSupportedYet(
            context,
            "a generic argument that is a literal of another type than 'Int'",
            range);
        return m_values.getErrorValue();
    }

    // The language lets any other expression be the argument of a value parameter
    // when its value is known without running the program, as the value of `N + 1`
    // is. Nothing evaluates an expression to a constant yet. We report such a term
    // here: `evaluateStaticTerm` would report that it expected a type, which is not
    // what a value parameter expects.
    //
    if (isExpressionTerm(term))
    {
        diagnoseNotSupportedYet(
            context,
            "a generic argument that is an expression other than an integer literal",
            range);
        return m_values.getErrorValue();
    }

    // Any other term that we take denotes a static value: a type, or a declaration
    // such as a generic value parameter.
    //
    return evaluateStaticTerm(context, term);
}

/// Is `value` a *compile-time value*, as the documentation of
/// `AcceptanceOfGenericArgument` defines it: a constant of the type `Int`, or a
/// reference to a generic value parameter?
///
static bool isCompileTimeValue(const Value* value)
{
    if (isValueOfClass(value, ValueClass::IntValue))
        return true;
    if (!isValueOfClass(value, ValueClass::Path))
        return false;
    return getContentOfPath(value)->contentClass == DeclContentClass::GenericValueParam;
}

/// Is `value` a reference to a compile-time constant, which a `@Compile let`
/// declares?
///
static bool isReferenceToCompileTimeConstant(const Value* value)
{
    if (!isValueOfClass(value, ValueClass::Path))
        return false;
    return getContentOfPath(value)->contentClass == DeclContentClass::CompileTimeConstant;
}

AcceptanceOfGenericArgument Checker::getAcceptanceOfGenericArgument(
    const CheckContext& context,
    const DeclBinding* parameter,
    const Value* argument)
{
    // A type parameter accepts a type that a variable can have.
    //
    if (parameter->content->contentClass == DeclContentClass::GenericTypeParam)
    {
        if (isProperType(argument))
            return AcceptanceOfGenericArgument::Accepted;
        return AcceptanceOfGenericArgument::NotAccepted;
    }

    // A value parameter accepts a compile-time value of its type. A diagnostic has
    // reported a parameter whose type has an error, and we cannot tell whether such a
    // parameter accepts the argument.
    //
    SLANG_ASSERT(parameter->content->contentClass == DeclContentClass::GenericValueParam);
    const Value* typeOfParameter = requireFact(context.run, Analysis::Signature, parameter).value;
    if (isValueOfClass(typeOfParameter, ValueClass::ErrorValue))
        return AcceptanceOfGenericArgument::BlockedByError;
    if (!isCompileTimeValue(argument))
    {
        // The language also lets a compile-time constant be the argument. Its value
        // is its initial value, which nothing evaluates to a constant yet.
        //
        if (isReferenceToCompileTimeConstant(argument))
            return AcceptanceOfGenericArgument::NotSupported;
        return AcceptanceOfGenericArgument::NotAccepted;
    }

    // A diagnostic has reported an argument whose type has an error, which is a
    // reference to a value parameter whose type has one.
    //
    const Value* typeOfArgument = getTypeOfCompileTimeValue(context, argument);
    if (isValueOfClass(typeOfArgument, ValueClass::ErrorValue))
        return AcceptanceOfGenericArgument::BlockedByError;

    // The type of the parameter is stated in terms of the generic parameters of its
    // declaration, and the type of the argument in terms of the code that states the
    // argument. We can compare the two as they are only because
    // `getTypeOfGenericValueParam` gives no type but `Int`, which names no generic
    // parameter. A value parameter of a type that names one would need that type at
    // the generic arguments before it.
    //
    if (typeOfArgument == typeOfParameter)
        return AcceptanceOfGenericArgument::Accepted;
    return AcceptanceOfGenericArgument::NotAccepted;
}

/// Get the type of `value`, a compile-time value.
///
const Value* Checker::getTypeOfCompileTimeValue(const CheckContext& context, const Value* value)
{
    // The type of a constant is its classifier, and the type of a reference to a
    // value parameter is the type that the parameter states.
    //
    if (isValueOfClass(value, ValueClass::IntValue))
        return getStoredClassifier(value);
    return getTypeOfReference(context, value);
}

/// Report why `parameter` does not accept `argument`, the value of a generic argument
/// that the source text states at `range`, or that the checker does not support the
/// argument yet. `acceptance` is what `getAcceptanceOfGenericArgument` gives for the
/// two, and must not be `Accepted`.
///
/// The function reports nothing when `acceptance` is `BlockedByError`, because a
/// diagnostic has then reported what keeps the checker from telling.
///
void Checker::reportGenericArgumentNotAccepted(
    const CheckContext& context,
    const DeclBinding* parameter,
    const Value* argument,
    AcceptanceOfGenericArgument acceptance,
    SourceRange range)
{
    switch (acceptance)
    {
    case AcceptanceOfGenericArgument::Accepted:
        SLANG_UNREACHABLE("a report about a generic argument that its parameter accepts");

    case AcceptanceOfGenericArgument::BlockedByError:
        return;

    case AcceptanceOfGenericArgument::NotSupported:
        diagnoseNotSupportedYet(
            context,
            "a generic argument that is a compile-time constant",
            range);
        return;

    case AcceptanceOfGenericArgument::NotAccepted:
        break;
    }

    // A type parameter expects a type, and the report says what the argument is
    // instead.
    //
    StringBuilder whatWeGot;
    appendDescriptionOfValue(whatWeGot, argument);
    if (parameter->content->contentClass == DeclContentClass::GenericTypeParam)
    {
        diagnose(
            context,
            Diagnostics::ExpectedAType{.whatWeGot = whatWeGot.produceString(), .expr = range});
        return;
    }

    // A value parameter expects a compile-time value, and one of its own type.
    //
    if (!isCompileTimeValue(argument))
    {
        diagnose(
            context,
            Diagnostics::ExpectedAValue{.whatWeGot = whatWeGot.produceString(), .location = range});
        return;
    }
    StringBuilder expectedText;
    appendValue(expectedText, requireFact(context.run, Analysis::Signature, parameter).value);
    StringBuilder actualText;
    appendValue(actualText, getTypeOfCompileTimeValue(context, argument));
    diagnose(
        context,
        Diagnostics::TypeMismatch{
            .expectedType = expectedText.produceString(),
            .actualType = actualText.produceString(),
            .expr = range});
}

bool Checker::checkThatParameterAcceptsGenericArgument(
    const CheckContext& context,
    const DeclBinding* parameter,
    const Value* argument,
    SourceRange range)
{
    const AcceptanceOfGenericArgument acceptance =
        getAcceptanceOfGenericArgument(context, parameter, argument);
    if (acceptance == AcceptanceOfGenericArgument::Accepted)
        return true;
    reportGenericArgumentNotAccepted(context, parameter, argument, acceptance, range);
    return false;
}

GenericArgumentNotAccepted Checker::findFirstGenericArgumentNotAccepted(
    const CheckContext& context,
    const DeclBinding* generic,
    ConstArrayView<const Value*> arguments)
{
    const ConstArrayView<const DeclBinding*> parameters =
        getDeclaredParamsOfGeneric(generic->content);
    SLANG_ASSERT(arguments.getCount() <= parameters.getCount());
    GenericArgumentNotAccepted notAccepted;
    for (Index i = 0; i < arguments.getCount(); i++)
    {
        const AcceptanceOfGenericArgument acceptance =
            getAcceptanceOfGenericArgument(context, parameters[i], arguments[i]);
        if (acceptance == AcceptanceOfGenericArgument::Accepted)
            continue;
        notAccepted.index = i;
        notAccepted.acceptance = acceptance;
        break;
    }
    return notAccepted;
}

void Checker::reportGenericArgumentNotAccepted(
    const CheckContext& context,
    const DeclBinding* generic,
    const CSTGenericArgumentsClause* clause,
    ConstArrayView<const Value*> arguments,
    const GenericArgumentNotAccepted& notAccepted)
{
    SLANG_ASSERT(notAccepted.index != -1);
    reportGenericArgumentNotAccepted(
        context,
        getDeclaredParamsOfGeneric(generic->content)[notAccepted.index],
        arguments[notAccepted.index],
        notAccepted.acceptance,
        getRangeOfNode(*context.tree, clause->arguments[notAccepted.index]));
}

bool Checker::checkFitOfGenericArguments(
    const CheckContext& context,
    const DeclBinding* generic,
    Index argumentCount,
    SourceRange range)
{
    // A count that the declaration does not take is a mistake of the program,
    // whatever the checker supports, so we report it first.
    //
    const FitOfGenericArgumentCount fitOfCount =
        getFitOfGenericArgumentCount(generic, argumentCount);
    if (fitOfCount == FitOfGenericArgumentCount::WrongCount)
    {
        reportWrongCountOfGenericArguments(context, generic, argumentCount, range);
        return false;
    }

    switch (getObstacleToGenericArgumentsFor(generic))
    {
    case ObstacleToGenericArguments::HasPackParameter:
        diagnoseNotSupportedYet(
            context,
            "generic arguments for a declaration with a pack parameter",
            range);
        return false;

    case ObstacleToGenericArguments::HasWhereClauseWithoutWitnessParam:
        diagnoseNotSupportedYet(
            context,
            "generic arguments for a declaration that states a `where` clause whose "
            "proposition is no conformance",
            range);
        return false;

    case ObstacleToGenericArguments::None:
        break;
    }

    if (fitOfCount == FitOfGenericArgumentCount::LeavesParameterToDefaultValue)
    {
        diagnoseNotSupportedYet(
            context,
            "generic arguments that leave out the argument of a parameter with a default value",
            range);
        return false;
    }
    return true;
}

void Checker::reportWrongCountOfGenericArguments(
    const CheckContext& context,
    const DeclBinding* generic,
    Index argumentCount,
    SourceRange range)
{
    // The source text writes an argument for each parameter that the generic
    // parameters clause declares, and none for a witness parameter.
    //
    const Index parameterCount = getDeclaredParamsOfGeneric(generic->content).getCount();
    diagnose(
        context,
        Diagnostics::GenericSpecializationArityMismatch{
            .expectedCount = String(int64_t(parameterCount)),
            .actualCount = String(int64_t(argumentCount)),
            .location = range});
}

const Value* Checker::getArrayTypeOfSubscriptTerm(
    const CheckContext& context,
    const CSTSubscriptTerm* term,
    const Value* elementType)
{
    // The type `T[N]` is the struct `Array` of the core module at the generic
    // arguments `T` and `N`, so the term must state exactly one element count. The
    // language also has the type `T[]`, of an array whose type does not state how
    // many elements it has, which we do not handle yet.
    //
    // A diagnostic has reported an element type with an error, and the term then
    // gets no report about how many element counts it states.
    //
    const auto& argumentNodes = term->arguments->arguments;
    const SourceRange range = getRangeOfNode(*context.tree, term);
    const bool doesElementTypeHaveError = doesTypeHaveError(elementType);
    if (argumentNodes.getCount() == 0)
    {
        if (!doesElementTypeHaveError)
            diagnoseNotSupportedYet(context, "an array type that states no element count", range);
        return m_values.getErrorValue();
    }
    if (argumentNodes.getCount() > 1)
    {
        if (!doesElementTypeHaveError)
            diagnose(context, Diagnostics::MultiDimensionalArrayNotSupported{.expr = range});
        return m_values.getErrorValue();
    }

    // The element count is the generic argument of a value parameter, so we evaluate
    // it as we evaluate a generic argument, which reports a mistake in the count
    // whatever the element type is. A diagnostic has then reported an element type or
    // an element count that has an error.
    //
    auto positional = as<CSTPositionalArgument>(argumentNodes[0]);
    SLANG_ASSERT(positional);
    const Value* elementCount = evaluateGenericArgument(context, positional->value);
    if (doesElementTypeHaveError || doesTypeHaveError(elementCount))
        return m_values.getErrorValue();
    return getArrayTypeOfSubscriptTermAtElementCount(
        context,
        term,
        elementType,
        elementCount,
        getRangeOfNode(*context.tree, positional));
}

const Value* Checker::getArrayTypeOfSubscriptTermAtElementCount(
    const CheckContext& context,
    const CSTSubscriptTerm* term,
    const Value* elementType,
    const Value* elementCount,
    SourceRange rangeOfElementCount)
{
    // The parameters of the struct say what the two generic arguments must be: a
    // proper type, and a compile-time value of the type `Int`. We test both, so that
    // each mistake gets its report.
    //
    const ConstArrayView<const DeclBinding*> parameters =
        getDeclaredParamsOfGeneric(getBindingOfPath(getArrayStruct())->content);
    SLANG_ASSERT(parameters.getCount() == 2);
    const bool isElementTypeAccepted = checkThatParameterAcceptsGenericArgument(
        context,
        parameters[0],
        elementType,
        getRangeOfNode(*context.tree, term->base));
    const bool isElementCountAccepted = checkThatParameterAcceptsGenericArgument(
        context,
        parameters[1],
        elementCount,
        rangeOfElementCount);
    if (!isElementTypeAccepted || !isElementCountAccepted)
        return m_values.getErrorValue();

    return getArrayTypeAt(context, elementType, elementCount);
}

const Value* Checker::getArrayTypeAt(
    const CheckContext& context,
    const Value* elementType,
    const Value* elementCount)
{
    // The struct `Array` states no constraint, so nothing keeps it from having a
    // reference at these generic arguments.
    //
    const Value* arguments[] = {elementType, elementCount};
    const SpecializationOfGeneric specialization =
        specializeGenericAtArguments(context, getArrayStruct(), makeConstArrayView(arguments, 2));
    SLANG_ASSERT(specialization.kind == SpecializationOfGeneric::Kind::Specialized);
    return specialization.reference;
}

bool Checker::isArrayType(const Value* type)
{
    if (!isValueOfClass(type, ValueClass::SpecializedValue))
        return false;
    return getBindingOfPath(type) == getBindingOfPath(getArrayStruct());
}

/// Get the function type that `term` denotes.
///
const Value* Checker::evaluateFunctionTypeTerm(
    const CheckContext& context,
    const CSTFunctionTypeTerm* term)
{
    // A function type writes its parameter types between parentheses, or writes one
    // parameter type without them.
    //
    List<FuncTypeParamDesc> params;
    if (term->parameterTypes)
    {
        const auto& types = term->parameterTypes->types;
        for (Index i = 0; i < types.getCount(); i++)
        {
            FuncTypeParamDesc param;
            param.type = checkParameterTypeTerm(context, types[i], param.passingMode);
            params.add(param);
        }
    }
    else if (term->parameterType)
    {
        FuncTypeParamDesc param;
        param.type = checkParameterTypeTerm(context, term->parameterType, param.passingMode);
        params.add(param);
    }

    // As for a declaration, a `throws` clause states the type of the errors.
    //
    const Value* errorType = nullptr;
    if (const CSTThrowsClause* throwsClause = findThrowsClause(term->effects))
        errorType = checkTypeTerm(context, throwsClause->errorType);

    const Value* resultType = checkTypeTerm(context, term->resultType);
    return m_values.getFuncType(
        makeConstArrayView(params.getBuffer(), params.getCount()),
        resultType,
        errorType);
}

/// Check `term` as the type of a parameter of a function type, and set
/// `outPassingMode` to the passing mode that the term states before the type.
///
const Value* Checker::checkParameterTypeTerm(
    const CheckContext& context,
    const CSTTerm* term,
    PassingMode& outPassingMode)
{
    return checkTypeTerm(context, takePassingModeOffTerm(*context.tree, term, outPassingMode));
}

const Value* Checker::getReferenceFromInside(
    const CheckContext& context,
    const DeclBinding* binding)
{
    // The normal form of a reference is direct for a module, for a declaration
    // directly in the scope of a module, and for a parameter of any kind. Every other
    // declaration is a member of a declaration, and its reference goes through the
    // self reference of that declaration.
    //
    const Scope* scope = binding->scope;
    if (!scope)
        return m_values.getDirectDeclRef(binding);

    // A local variable has a direct reference as well: it is declared in no
    // declaration that a reference could go through.
    //
    if (binding->content->contentClass == DeclContentClass::LocalBinding)
        return m_values.getDirectDeclRef(binding);
    const DeclContent* owner = scope->owner;
    if (owner->contentClass == DeclContentClass::Module || scope == owner->parameterScope)
        return normalizeReference(context, m_values.getDirectDeclRef(binding));

    // Only a declaration with a scope of members owns a member, and a type alias has
    // no such scope, so the self reference of the owner is a path.
    //
    const Value* base = getSelfReference(context, owner->binding);
    SLANG_ASSERT(isValueOfClass(base, ValueClass::Path));
    return normalizeReference(context, m_values.getStaticMemberRef(base, binding));
}

const Value* Checker::getSelfReference(const CheckContext& context, const DeclBinding* binding)
{
    const Value* reference = getReferenceFromInside(context, binding);
    if (reference == m_values.getErrorValue())
        return reference;

    // Inside a generic declaration, each generic parameter stands for the argument
    // that a use of the declaration gives it, so the declaration is reached there at
    // the parameters themselves.
    //
    const DeclContent* content = binding->content;
    if (content->contentClass != DeclContentClass::Generic)
        return reference;
    List<const Value*> arguments;
    for (const DeclBinding* parameter : content->parameterScope->bindings)
        arguments.add(m_values.getDirectDeclRef(parameter));
    return normalizeReference(
        context,
        m_values.getSpecializedValue(
            reference,
            makeConstArrayView(arguments.getBuffer(), arguments.getCount())));
}

const Value* Checker::getReferenceToMember(
    const CheckContext& context,
    const Value* container,
    const DeclBinding* member)
{
    // A declaration directly in the scope of a module has a direct reference as its
    // normal form, however a term reaches it. Any other member is reached through the
    // reference to its container.
    //
    if (member->scope->owner->contentClass == DeclContentClass::Module)
        return normalizeReference(context, m_values.getDirectDeclRef(member));

    // A term reaches a requirement of an interface through a witness that a type
    // conforms to the interface, and the reference then says which type provides the
    // requirement.
    //
    if (isAbstractWitness(container))
        return m_values.getDynamicMemberRef(container, member);
    return normalizeReference(context, m_values.getStaticMemberRef(container, member));
}

const Value* Checker::getTypeOfReference(const CheckContext& context, const Value* reference)
{
    const Value* type =
        requireFact(context.run, Analysis::Signature, getBindingOfPath(reference)).value;

    // A requirement is stated in terms of the parameters of its interface, and a
    // reference through a witness has the type of the requirement at the arguments
    // of the proposition that the witness proves. That proposition is never the
    // error value, by how such a reference comes about:
    //
    // - A term reaches a requirement through a witness whose scope of requirements
    //   `getScopeOfRequirementsOfWitness` gives, and that function gives no scope
    //   for a witness whose proposition is the error value.
    // - A name inside an interface reaches a requirement through the self witness of
    //   the interface, whose proposition is never the error value.
    // - The reference to the conformance requirement of a base of an associated
    //   type through a witness is built for the associated type through that same
    //   witness, and a type of that form comes about in one of the two ways above.
    // - The reference to the conformance requirement of a base of an interface
    //   through a witness comes about only for a witness whose proposition is a
    //   conformance proposition. The functions that gather the witnesses of a type
    //   build it for a witness whose proposition `findKnownPropositionOfWitness`
    //   gives, which is never the error value. `getRequirementThroughConformance`
    //   builds it for a witness that has a fact of `Satisfaction`, and
    //   `computeSatisfaction` asserts that such a witness has a conformance
    //   proposition. `getWitnessOfNominalTypeFromInside` builds again, in the terms of
    //   the nominal type, a reference that came about in one of those two ways.
    // - A substitution replaces the witness of a reference by a witness that
    //   `findWitness` found for a proposition, which is then the proposition of that
    //   witness.
    //
    if (reference->valueClass == ValueClass::DynamicMemberRef)
    {
        const Value* witness = getBaseOfPath(reference);
        const Value* proposition = getPropositionOfWitness(context, witness);
        SLANG_ASSERT(isValueOfClass(proposition, ValueClass::ConformanceProposition));
        return substituteArgumentsOfWitness(context, type, witness, proposition);
    }
    return substituteArgumentsOfPath(context, type, reference);
}

/// Get the normal form of `path`, a reference to a declaration.
///
const Value* Checker::normalizeReference(const CheckContext& context, const Value* path)
{
    // A type alias is another name for a type, and the type is the normal form of a
    // reference to the alias. A generic alias names a type only once it is
    // specialized, and then names its type at the generic arguments.
    //
    if (getContentOfPath(path)->contentClass == DeclContentClass::TypeAlias)
        return getTypeOfReference(context, path);
    return path;
}

} // namespace SlangRemastered
