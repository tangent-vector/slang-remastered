// slang-remastered-term-checking.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"
#include "slang-remastered/front-end/checker/slang-remastered-lookup.h"

//
// # Checking Terms
//
// This file implements the second of the two steps in which the checker reads a term,
// and the one way from a checked term to the value that the term denotes.
// `prepareTerm`, in `slang-remastered-term-preparation.cpp`, is the first step, and the
// comment at the top of that file describes both steps and defines *prepared term*,
// *checked term* and *classifier*.
//
// - `checkTerm` prepares a term and checks it against the classifier that is expected
//   of it. `checkPreparedTerm` does the same for a term that its caller has prepared.
//   Every position that expects one classifier of a term goes through one of the two:
//   the type of a variable, a base of a struct, of an extension or of an interface, a
//   generic argument, an argument of a call, the condition of a statement. The result
//   is a checked term whose classifier is the expected one, or an error term.
// - `settleTerm` gives the checked term of a prepared term of which no classifier is
//   expected, and `coerceCheckedTerm` is the subsumption rule, by which a checked term
//   stands where a classifier is expected.
// - `checkTermOfAnyClassifier` checks a term in the one position that expects no one
//   classifier: a base of an enum, which names an interface or a tag type.
// - `evaluateExpr` is the one function that evaluates a checked term, for a position
//   that requires its value at a given *rate* or earlier: at compile time, or at link
//   time. It reports nothing.
// - `getValueOfTerm` gives the value that `evaluateExpr` finds for a checked term, and
//   reports a term without one. Every position that needs the value of a term and
//   reports one without a value goes through it.
// - `checkAndGetValueOfProperTypeTerm` and `checkAndGetValueOfInterfaceTerm` combine
//   `checkTerm` and `getValueOfTerm` for the positions that need the value of a term of
//   one classifier: the type of a variable, and the interface of a constraint or of a
//   base.
// - `judgeGenericArgument` checks a generic argument against the classifier of the
//   declared parameter that takes it, and evaluates the checked argument at link time.
//   It gives a judgment in place of a report that the parameter does not accept the
//   argument, because another declaration with the same name can accept an argument
//   that one declaration does not.
//
// `evaluateExpr` gives a `ValueExpr` the value that it holds, unless that value is a
// reference to a variable: a constant, a type, and a reference to a function are each
// their own value. Beyond that, the function computes a call of a function of the core
// module that states a known operation, and it follows a compile-time constant to its
// initial value. The value of such a call is a stuck call, which is a value of its own
// that `hir.md` describes, when an argument is not known yet or the operation gives no
// value for the arguments. The function evaluates no call of any other function.
//
// The file also holds what `prepareTerm` needs in order to give a name its meaning:
//
// - Two kinds of name get their meaning before the lookup, because no declaration in a
//   scope that the lookup reaches gives it. `findTypeThatNameThisDenotes` gives the
//   name `This` the type of the declaration around the term, and
//   `findRequirementOfBaseThatNameDenotes` gives a name inside an interface the
//   requirement of a base of the interface.
// - `lookUpNameFromCode` looks a name up for a term. Inside an extension, it lets the
//   lookup reach the members of the extended type.
// - `getReferenceFromInside`, `getReferenceToMember` and `normalizeReference` build
//   the reference to a declaration in its one normal form, so that two terms that name
//   one declaration give one value.
//
// One mistake in the source text gives one diagnostic. A function of this file that
// returns a checked term or the value of a term reports a mistake that it finds itself,
// and returns an error term or the error value for it. It reports nothing about a
// mistake that a diagnostic has already reported: a term whose part has an error, a
// checked term that is an error term, or an expected classifier with an error.
// `evaluateExpr` and `judgeGenericArgument` say in their results that such an error
// blocks them, and their callers then report nothing either.
//
// A term with generic arguments, as in `Box<Int>`, denotes what a generic declaration
// wraps, at those arguments. `specializeGenericAtPreparedArguments` builds the
// reference for a term that names one declaration, once `checkFitOfGenericArguments`
// has said that the checker takes the arguments for the declaration, and
// `judgeGenericArguments` has found a value for each argument. The reference also
// states a witness for each constraint of the declaration, which
// `specializeGenericAtArguments` finds, and the term has an error when a constraint
// does not hold for the arguments. Code inside a generic declaration reaches the
// declaration at its own generic parameters, without stating arguments:
// `getSelfReference` builds that reference, so a member `x` of `struct Box<T>` is
// `Box<T>.x` for the code of the struct. Other code reaches the member as `Box<Int>.x`,
// and `getTypeOfReference` gives its type there: the type of `x` with `Int` substituted
// for `T`.
//
// The type `T[N]`, of the arrays of `N` elements of the type `T`, is the struct `Array`
// of the core module at the generic arguments `T` and `N`.
// `getArrayTypeOfSubscriptTerm` builds that reference from a subscript term whose base
// is no proper value. The element type and the element count are generic arguments of
// that struct, and the rule for the generic arguments of every generic declaration
// checks them, so that rule reports a base that is no type.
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
// the self witness of the interface, and `prepareNameWithoutGenericArguments` builds
// that reference for the name of an associated type.
//

namespace SlangRemastered
{

/// Find the interface whose bases could require a member with the name `name`, for a
/// term whose names are looked up from `scope`: the content of the innermost interface
/// whose member scope lies around the term, when neither that member scope nor a scope
/// between it and the term holds a declaration with the name. Returns null when no
/// interface lies around the term in that way.
///
/// The scope of the generic parameters of a generic interface is outside its body. The
/// bases, the constraints and the `where` clauses of the interface are looked up from
/// that scope, and none of them can name a member of the interface.
///
static const DeclContent* findInterfaceWhoseBasesCouldRequireName(
    const Scope* scope,
    UnownedStringSlice name)
{
    for (; scope; scope = scope->parent)
    {
        // A declaration with the name that stands nearer to the term than the bases of
        // the interface is what the name means, and the lookup finds it.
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

/// Find the innermost extension whose member scope is `scope` or lies around it.
/// Returns null when `scope` lies in the body of no extension.
///
/// The scope of the generic parameters of a generic extension is outside its body. The
/// term of the extended type, the bases and the `where` clauses of the extension are
/// looked up from the scope around its members, so the extension lies around none of
/// them.
///
static const DeclContent* findInnermostExtensionAround(const Scope* scope)
{
    for (; scope; scope = scope->parent)
    {
        // The walk goes on past the scopes of every declaration that is no extension,
        // and past a scope of an extension that is not its member scope.
        //
        const DeclContent* owner = scope->owner;
        if (owner->contentClass != DeclContentClass::Extension)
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

    // We walk outward to the member scope of the innermost nominal type declaration,
    // interface or extension, which is what gives the name its meaning. A declaration
    // with the name `This` that stands in a scope on the way, or in that member scope,
    // is nearer to the term than that meaning, so the name means the declaration with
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

LookupFromCode Checker::lookUpNameFromCode(
    const CheckContext& context,
    const Scope* scope,
    UnownedStringSlice name)
{
    // Outside every extension, the scopes around the code hold every declaration that
    // the code can name.
    //
    LookupFromCode lookup;
    const DeclContent* extension = findInnermostExtensionAround(scope);
    if (!extension)
    {
        lookup.result = lookUpName(scope, name);
        return lookup;
    }

    // The fact of `ExtendedType` is the error value for an extended type that a
    // diagnostic has reported. We do not know the members of the type that the
    // extension was meant to extend, so the lookup reaches none of them. A name that a
    // scope around the code declares keeps that meaning, although a member of the
    // extended type could have shadowed it, so that we still report the other mistakes
    // of the code.
    //
    lookup.extendedType =
        requireFact(context.run, Analysis::ExtendedType, extension->binding).value;
    if (isErrorValue(lookup.extendedType))
    {
        lookup.result = lookUpName(scope, name);
        return lookup;
    }

    // An extended type is a nominal type, whose members are the declarations of its
    // member scope.
    //
    ExtensionAroundLookup scopesOfExtension;
    scopesOfExtension.memberScopeOfExtension = extension->memberScope;
    scopesOfExtension.memberScopeOfExtendedType = getMemberScopeOfContainer(lookup.extendedType);
    SLANG_ASSERT(scopesOfExtension.memberScopeOfExtendedType);
    lookup.result = lookUpNameInsideExtension(scope, name, scopesOfExtension);
    return lookup;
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

// ## Checking a Term Against a Classifier
//
// The checker reads a prepared term in one of two ways. Where a classifier is expected
// of the term, `checkPreparedTerm` checks the term against it. Where none is expected,
// `settleTerm` settles the term by its defaults. Either gives a checked term, and
// either dispatches on the kind of the prepared term, with a rule for each kind.
//
// A term that preparing has settled has its classifier already, and the rule for it is
// the subsumption rule: `coerceCheckedTerm` finds the implicit conversion from that
// classifier to the expected one, and applies it. A term of any other kind waits for a
// classifier, and its rule says what an expected classifier decides about it. Where the
// expected classifier decides nothing, the rule settles the term and coerces the
// result. A name of functions is the exception: only a call can finish it, so its rule
// reports it.
//

BodyNode* Checker::checkTerm(
    const CheckContext& context,
    const CSTTerm* term,
    const Value* expectedClassifier)
{
    return checkPreparedTerm(context, prepareTerm(context, term), expectedClassifier);
}

BodyNode* Checker::checkTermOfAnyClassifier(const CheckContext& context, const CSTTerm* term)
{
    const PreparedTerm prepared = prepareTerm(context, term);
    switch (prepared.kind)
    {
    // The language expects a type or an interface of the term, and no proper value, so
    // a tuple is the tuple type of its elements, which the check against the kind of
    // proper types makes.
    //
    case PreparedTerm::Kind::Tuple:
        return checkPreparedTerm(context, prepared, m_values.getKindOfProperTypes());

    // Only a call chooses among the functions that a name finds, so a name of functions
    // is no checked term. The language expects no one classifier of the term, so no
    // report can name a classifier that the term lacks, and we report the term as one
    // that is no type, which the check against the kind of proper types does.
    //
    case PreparedTerm::Kind::OverloadSet:
        return checkPreparedTerm(context, prepared, m_values.getKindOfProperTypes());

    default:
        break;
    }

    // We settle any other term, and read it when it is a place.
    //
    return readIfPlace(settleTerm(context, prepared));
}

BodyNode* Checker::settleTerm(const CheckContext& context, const PreparedTerm& prepared)
{
    switch (prepared.kind)
    {
    // Preparing the term has settled it.
    //
    case PreparedTerm::Kind::Checked:
        return prepared.expr;

    // A literal is the constant of its default type.
    //
    case PreparedTerm::Kind::Literal:
        return createExprOfLiteral(context, prepared, prepared.defaultType);

    // A tuple of which nothing is expected is a value whose elements are proper values.
    //
    case PreparedTerm::Kind::Tuple:
        return settleTupleAsProperValue(context, prepared);

    // The default types of its arguments choose the callee of a pending call.
    //
    case PreparedTerm::Kind::PendingCall:
        return settlePendingCall(context, prepared);

    // Only a call chooses among the functions of a name, and a function as a value
    // needs a node class that the HIR does not have yet.
    //
    case PreparedTerm::Kind::OverloadSet:
        diagnoseNotSupportedYet(
            context,
            "a function that is used as a value",
            getRangeOfNode(*context.tree, prepared.syntax));
        return createErrorExpr(prepared.syntax);
    }
    SLANG_UNREACHABLE("a prepared term has no kind");
}

BodyNode* Checker::readIfPlace(BodyNode* checkedTerm)
{
    // A term that denotes no place gives its value itself.
    //
    if (!checkedTerm->isPlace)
        return checkedTerm;

    // A place that is used as a value is read, and every place that the checker makes
    // allows reading.
    //
    SLANG_ASSERT((checkedTerm->accesses & Access::Read) != 0);
    return createReadOfPlace(checkedTerm->syntaxNode, checkedTerm);
}

BodyNode* Checker::settleTermAsProperValue(
    const CheckContext& context,
    const PreparedTerm& prepared)
{
    // A proper value is a term whose classifier is a proper type. A term with any other
    // classifier denotes a type, an interface, a module or a generic declaration, and
    // the report says which. An error term, which a diagnostic has reported, passes as
    // a proper value, because the error value stands in for a proper type.
    //
    BodyNode* settled = settleTerm(context, prepared);
    if (!isProperValue(settled))
    {
        StringBuilder whatWeGot;
        appendDescriptionOfCheckedTerm(context, whatWeGot, settled);
        diagnose(
            context,
            Diagnostics::ExpectedAValue{
                .whatWeGot = whatWeGot.produceString(),
                .location = getRangeOfNode(*context.tree, prepared.syntax)});
        return createErrorExpr(prepared.syntax);
    }
    return readIfPlace(settled);
}

BodyNode* Checker::settleTermAsProperValueInsideParameterGroups(
    const CheckContext& context,
    const PreparedTerm& prepared)
{
    // The element of a parameter group is a place, which we read for its value. A term
    // that is no parameter group, as an error term is none, stays as it is.
    //
    BodyNode* settled = settleTermAsProperValue(context, prepared);
    return readIfPlace(getTermInsideParameterGroups(settled));
}

BodyNode* Checker::trySettleTermAsValueOfIntegerType(
    const CheckContext& context,
    const PreparedTerm& prepared)
{
    // We settle the term in a new universe, as `tryCheckPreparedTerm` checks one. A
    // term whose settling reports an error has given no value.
    //
    Universe universe(context);
    BodyNode* value = settleTermAsProperValueInsideParameterGroups(context, prepared);
    if (universe.hasReportedError())
        return nullptr;

    // A value of any other type is not what the caller takes, and the universe goes
    // with what settling has reported in it.
    //
    if (!isIntegerType(value->classifier))
        return nullptr;
    universe.commit();
    return value;
}

BodyNode* Checker::checkTermAsBool(const CheckContext& context, const PreparedTerm& prepared)
{
    return checkPreparedTerm(context, prepared, getCoreType(CoreType::Bool));
}

// ### The Subsumption Rule
//

ImplicitConversion Checker::findImplicitConversion(
    const Value* classifier,
    const Value* expectedClassifier)
{
    ImplicitConversion conversion;

    // A value of a classifier stands where that classifier is expected, as it is.
    //
    if (classifier == expectedClassifier)
    {
        conversion.kind = ImplicitConversion::Kind::Identity;
        return conversion;
    }

    // A classifier with an error is the result of a mistake that a diagnostic has
    // reported. That it differs from the other classifier says nothing more, so we
    // cannot tell whether the code means a conversion.
    //
    if (doesValueHaveError(classifier))
    {
        conversion.kind = ImplicitConversion::Kind::BlockedByError;
        return conversion;
    }
    if (doesValueHaveError(expectedClassifier))
    {
        conversion.kind = ImplicitConversion::Kind::BlockedByError;
        return conversion;
    }

    // A value of any classifier but a parameter group type converts to no other
    // classifier.
    //
    if (!isParameterGroupType(classifier))
    {
        conversion.kind = ImplicitConversion::Kind::None;
        return conversion;
    }

    // A parameter group stands where its element does, so it converts to whatever its
    // element converts to. The conversion of the element says how many parameter groups
    // it goes into in turn, which is none for the identity.
    //
    const ImplicitConversion conversionOfElement =
        findImplicitConversion(getElementTypeOfParameterGroupType(classifier), expectedClassifier);

    // When the element does not convert, neither does the parameter group, and for the
    // same reason, so we return what we found for the element.
    //
    if (!doesImplicitConversionExist(conversionOfElement))
        return conversionOfElement;
    conversion.kind = ImplicitConversion::Kind::ElementOfParameterGroup;
    conversion.parameterGroupCount = conversionOfElement.parameterGroupCount + 1;
    return conversion;
}

BodyNode* Checker::applyImplicitConversion(const ImplicitConversion& conversion, BodyNode* value)
{
    SLANG_ASSERT(!value->isPlace);
    switch (conversion.kind)
    {
    // The converted value is the value itself.
    //
    case ImplicitConversion::Kind::Identity:
        return value;

    // The element of a parameter group is a place, and the converted value is what a
    // read of that place gives.
    //
    case ImplicitConversion::Kind::ElementOfParameterGroup:
        return readIfPlace(
            createElementOfNestedParameterGroups(value, conversion.parameterGroupCount));

    case ImplicitConversion::Kind::None:
    case ImplicitConversion::Kind::BlockedByError:
        break;
    }
    SLANG_UNREACHABLE("a conversion that does not exist, or that has no kind");
}

BodyNode* Checker::coerceCheckedTerm(
    const CheckContext& context,
    BodyNode* checkedTerm,
    const Value* expectedClassifier)
{
    const ImplicitConversion conversion =
        findImplicitConversion(checkedTerm->classifier, expectedClassifier);
    switch (conversion.kind)
    {
    // No value of the classifier of the term stands where the expected classifier is
    // expected, which is the mistake that we report.
    //
    case ImplicitConversion::Kind::None:
        reportTermWithoutImplicitConversion(context, checkedTerm, expectedClassifier);
        return createErrorExpr(checkedTerm->syntaxNode);

    // A diagnostic has reported the error that keeps us from telling whether the term
    // converts. An error term is such a term.
    //
    case ImplicitConversion::Kind::BlockedByError:
        return createErrorExpr(checkedTerm->syntaxNode);

    default:
        break;
    }

    // A conversion works on a value, and a place that is used as a value is read.
    //
    return applyImplicitConversion(conversion, readIfPlace(checkedTerm));
}

// ### Parameter Groups
//
// A *parameter group* is a proper value of a parameter group type, and it stands where
// its element does. Five mechanisms of the checker bring that about, and each of them
// goes into a parameter group that is the element of another:
//
// - The implicit conversion from a parameter group to its element, which
//   `findImplicitConversion` gives, lets a parameter group check against each
//   classifier that its element checks against.
// - A member term whose base is a parameter group names a member of the element, and
//   `prepareMemberWithoutGenericArguments` gets that base from
//   `getTermInsideParameterGroups`.
// - A subscript term whose base is a parameter group applies to the element, and
//   `prepareSubscriptTermWithBase` gets that base in the same way.
// - Code that chooses by the type of a value what the source text means, and that
//   expects no type of the value, chooses by the type of the element. It settles a term
//   with `settleTermAsProperValueInsideParameterGroups`, or asks
//   `getTypeInsideParameterGroupTypes` about a type.
// - The inference of generic arguments matches the declared type of a parameter with
//   the type of an argument or with the type of an element inside the argument, which
//   `getTypeAndTypesInsideParameterGroupTypes` lists.
//
// `checker.md` describes the five under "Expressions", with the terms in which a
// parameter group keeps its own type.
//
// The checker handles no declaration that states an implicit conversion yet, so the
// core module cannot state this behavior on the two structs of parameter groups, and
// the checker knows them as the core types `ConstantBuffer` and `ParameterBlock`.
//

bool Checker::isParameterGroupType(const Value* type)
{
    // The two core types of parameter groups differ in where a target keeps the
    // element, and a type of either is a parameter group type.
    //
    if (isTypeOfCoreType(type, CoreType::ConstantBuffer))
        return true;
    return isTypeOfCoreType(type, CoreType::ParameterBlock);
}

bool Checker::isParameterGroup(const BodyNode* checkedTerm)
{
    // A parameter group type is a proper type, so a term whose classifier is one is a
    // proper value. The term `ConstantBuffer<Int>` is no such term: it denotes the
    // type, and its classifier is the kind of the proper types.
    //
    return isParameterGroupType(checkedTerm->classifier);
}

const Value* Checker::getTypeInsideParameterGroupTypes(const Value* type)
{
    const Value* typeInside = type;
    while (isParameterGroupType(typeInside))
        typeInside = getElementTypeOfParameterGroupType(typeInside);
    return typeInside;
}

List<const Value*> Checker::getTypeAndTypesInsideParameterGroupTypes(const Value* type)
{
    List<const Value*> types;
    types.add(type);
    while (isParameterGroupType(types.getLast()))
        types.add(getElementTypeOfParameterGroupType(types.getLast()));
    return types;
}

BodyNode* Checker::createElementOfParameterGroup(BodyNode* parameterGroup)
{
    SLANG_ASSERT(!parameterGroup->isPlace);
    SLANG_ASSERT(isParameterGroupType(parameterGroup->classifier));

    // The element is no part of the value of the parameter group, which only names the
    // memory that holds the element. A program reads that memory and cannot write it,
    // so the element is a place that allows reading alone, whether or not the parameter
    // group is a place.
    //
    BodyNode* element =
        createNode(BodyNodeClass::ParameterGroupElement, parameterGroup->syntaxNode);
    element->classifier = getElementTypeOfParameterGroupType(parameterGroup->classifier);
    element->isPlace = true;
    element->accesses = AccessSet(Access::Read);
    setChild(element, parameterGroup);
    return element;
}

BodyNode* Checker::createElementOfNestedParameterGroups(
    BodyNode* parameterGroup,
    Index parameterGroupCount)
{
    SLANG_ASSERT(parameterGroupCount >= 1);

    // Each element but the last is a parameter group, which we read in order to go into
    // it.
    //
    BodyNode* element = createElementOfParameterGroup(parameterGroup);
    for (Index i = 1; i < parameterGroupCount; i++)
        element = createElementOfParameterGroup(readIfPlace(element));
    return element;
}

BodyNode* Checker::getTermInsideParameterGroups(BodyNode* term)
{
    // We read each parameter group in order to go into it.
    //
    BodyNode* termInside = term;
    while (isParameterGroup(termInside))
        termInside = createElementOfParameterGroup(readIfPlace(termInside));
    return termInside;
}

// ### The Rules of the Kinds That Wait for a Classifier
//

BodyNode* Checker::checkLiteral(
    const CheckContext& context,
    const PreparedTerm& literal,
    const Value* expectedClassifier)
{
    SLANG_ASSERT(literal.kind == PreparedTerm::Kind::Literal);

    // A literal is the constant of the expected type when it can have that type.
    //
    if (canLiteralHaveType(literal, expectedClassifier))
        return createExprOfLiteral(context, literal, expectedClassifier);

    // Any other classifier decides nothing about the literal, which is then the
    // constant of its default type, and the subsumption rule says whether that constant
    // stands where the classifier is expected.
    //
    return coerceCheckedTerm(context, settleTerm(context, literal), expectedClassifier);
}

ValueRef<TupleType> findTupleTypeThatGivesTupleItsElementTypes(
    const Value* classifier,
    const PreparedTerm& tuple)
{
    SLANG_ASSERT(tuple.kind == PreparedTerm::Kind::Tuple);

    // Only a tuple type states a type for each element of a tuple.
    //
    const ValueRef<TupleType> tupleType = as<TupleType>(classifier);
    if (!tupleType)
        return ValueRef<TupleType>();

    // The tuple type must state one type for each element that the tuple has.
    //
    if (getElementsOfTupleType(tupleType).getCount() != tuple.elements.getCount())
        return ValueRef<TupleType>();
    return tupleType;
}

BodyNode* Checker::checkTupleAsTupleType(const CheckContext& context, const PreparedTerm& tuple)
{
    // We check each element before we look at the result of any, so that each element
    // that is no type gets a report of its own.
    //
    List<const Value*> elementTypes;
    bool anyElementHasError = false;
    for (const PreparedTerm& element : tuple.elements)
    {
        const BodyNode* checkedElement =
            checkPreparedTerm(context, element, m_values.getKindOfProperTypes());
        const Value* elementType = getValueOfTerm(context, checkedElement, Rate::Link);
        if (isErrorValue(elementType))
            anyElementHasError = true;
        elementTypes.add(elementType);
    }

    // A tuple with an element that is no type denotes no type.
    //
    if (anyElementHasError)
        return createErrorExpr(tuple.syntax);
    return createValueExpr(
        context,
        tuple.syntax,
        m_values.getTupleType(
            makeConstArrayView(elementTypes.getBuffer(), elementTypes.getCount())));
}

BodyNode* Checker::checkTuple(
    const CheckContext& context,
    const PreparedTerm& tuple,
    const Value* expectedClassifier)
{
    SLANG_ASSERT(tuple.kind == PreparedTerm::Kind::Tuple);

    // Where a tuple type with as many elements as the tuple is expected, each element
    // of the tuple is checked against the corresponding element type of the expected
    // tuple type.
    //
    if (const ValueRef<TupleType> tupleType =
            findTupleTypeThatGivesTupleItsElementTypes(expectedClassifier, tuple))
    {
        return checkTupleAgainstTupleType(context, tuple, tupleType);
    }

    // The kind of proper types is expected only where a type stands, so the tuple there
    // is the tuple type of its elements.
    //
    if (expectedClassifier == m_values.getKindOfProperTypes())
        return checkTupleAsTupleType(context, tuple);

    // No tuple is an interface, whatever its elements are. We report the tuple as a
    // whole where the kind of interfaces is expected, and check none of its elements:
    // as the elements of a tuple type, each element that is an interface would get a
    // report of its own for this one mistake.
    //
    if (expectedClassifier == m_values.getKindOfInterfaces())
    {
        StringBuilder whatWeGot;
        appendDescriptionOfTerm(context, whatWeGot, tuple);
        reportTermWhereKindIsExpected(
            context,
            whatWeGot.produceString(),
            expectedClassifier,
            getRangeOfNode(*context.tree, tuple.syntax));
        return createErrorExpr(tuple.syntax);
    }

    // Any other classifier decides nothing about the elements of the tuple, which is
    // then a tuple of proper values, and the subsumption rule says whether that tuple
    // stands where the classifier is expected.
    //
    return coerceCheckedTerm(context, settleTerm(context, tuple), expectedClassifier);
}

BodyNode* Checker::checkOverloadSet(
    const CheckContext& context,
    const PreparedTerm& overloadSet,
    const Value* expectedClassifier)
{
    SLANG_ASSERT(overloadSet.kind == PreparedTerm::Kind::OverloadSet);

    // A diagnostic has reported an expected classifier with an error, which does not
    // say what the position expects of the name.
    //
    if (doesValueHaveError(expectedClassifier))
        return createErrorExpr(overloadSet.syntax);

    // A kind is expected where a type or an interface stands, and the report says that
    // the term names functions instead.
    //
    const SourceRange range = getRangeOfNode(*context.tree, overloadSet.syntax);
    if (Kind::contains(expectedClassifier))
    {
        StringBuilder whatWeGot;
        appendDescriptionOfTerm(context, whatWeGot, overloadSet);
        reportTermWhereKindIsExpected(
            context,
            whatWeGot.produceString(),
            expectedClassifier,
            range);
        return createErrorExpr(overloadSet.syntax);
    }

    // Any other expected classifier is a type, of which a function would be a value,
    // and a function as a value needs a node class that the HIR does not have yet.
    //
    diagnoseNotSupportedYet(context, "a function that is used as a value", range);
    return createErrorExpr(overloadSet.syntax);
}

BodyNode* Checker::tryCheckPreparedTerm(
    const CheckContext& context,
    const PreparedTerm& prepared,
    const Value* expectedClassifier,
    UniverseContents& outReports)
{
    // We run the check in a new universe. A check that reports an error has not given a
    // term that the caller can use, and the caller gets what it has reported.
    //
    Universe universe(context);
    BodyNode* checkedTerm = checkPreparedTerm(context, prepared, expectedClassifier);
    if (universe.hasReportedError())
    {
        outReports = universe.leaveAndTakeContents();
        return nullptr;
    }
    universe.commit();
    return checkedTerm;
}

BodyNode* Checker::tryCheckPreparedTerm(
    const CheckContext& context,
    const PreparedTerm& prepared,
    const Value* expectedClassifier)
{
    UniverseContents droppedReports;
    return tryCheckPreparedTerm(context, prepared, expectedClassifier, droppedReports);
}

BodyNode* Checker::checkPreparedTerm(
    const CheckContext& context,
    const PreparedTerm& prepared,
    const Value* expectedClassifier)
{
    switch (prepared.kind)
    {
    // A term that preparing has settled has its classifier, and the subsumption rule
    // says whether the term stands where the expected classifier is expected.
    //
    case PreparedTerm::Kind::Checked:
        return coerceCheckedTerm(context, prepared.expr, expectedClassifier);

    case PreparedTerm::Kind::Literal:
        return checkLiteral(context, prepared, expectedClassifier);

    case PreparedTerm::Kind::Tuple:
        return checkTuple(context, prepared, expectedClassifier);

    case PreparedTerm::Kind::PendingCall:
        return checkPendingCall(context, prepared, expectedClassifier);

    case PreparedTerm::Kind::OverloadSet:
        return checkOverloadSet(context, prepared, expectedClassifier);
    }
    SLANG_UNREACHABLE("a prepared term has no kind");
}

// ### Reports About a Term
//

void Checker::appendDescriptionOfCheckedTerm(
    const CheckContext& context,
    StringBuilder& builder,
    const BodyNode* checkedTerm)
{
    // A report calls any proper value "an expression".
    //
    if (isProperValue(checkedTerm))
    {
        builder << "an expression";
        return;
    }

    // Any other checked term denotes a type, an interface, a module or a generic
    // declaration, and the report names it. Such a term is a `ValueExpr`, so getting
    // what it denotes reports nothing.
    //
    appendDescriptionOfValue(builder, getValueOfTerm(context, checkedTerm, Rate::Link));
}

void Checker::appendDescriptionOfTerm(
    const CheckContext& context,
    StringBuilder& builder,
    const PreparedTerm& term)
{
    switch (term.kind)
    {
    case PreparedTerm::Kind::Checked:
        appendDescriptionOfCheckedTerm(context, builder, term.expr);
        return;

    // A report names functions by the name that the term finds them by.
    //
    case PreparedTerm::Kind::OverloadSet:
        builder << "function '" << term.name << "'";
        return;

    // A tuple that is not settled is neither a tuple of values nor a tuple type yet,
    // and a report calls it "a tuple".
    //
    case PreparedTerm::Kind::Tuple:
        builder << "a tuple";
        return;

    // A literal and a call are proper values, whatever type is expected of them.
    //
    case PreparedTerm::Kind::Literal:
    case PreparedTerm::Kind::PendingCall:
        builder << "an expression";
        return;
    }
    SLANG_UNREACHABLE("a prepared term has no kind");
}

void Checker::reportTermWhereKindIsExpected(
    const CheckContext& context,
    const String& whatWeGot,
    const Value* expectedKind,
    SourceRange range)
{
    // The kind of interfaces and the kind of proper types are the two kinds that the
    // checker expects of a term.
    //
    if (expectedKind == m_values.getKindOfInterfaces())
    {
        diagnose(context, Diagnostics::ExpectedAnInterface{.whatWeGot = whatWeGot, .expr = range});
        return;
    }
    SLANG_ASSERT(expectedKind == m_values.getKindOfProperTypes());
    diagnose(context, Diagnostics::ExpectedAType{.whatWeGot = whatWeGot, .expr = range});
}

void Checker::reportTermWithoutImplicitConversion(
    const CheckContext& context,
    const BodyNode* checkedTerm,
    const Value* expectedClassifier)
{
    const SourceRange range = getRangeOfNode(*context.tree, checkedTerm->syntaxNode);

    // A kind is expected of a term that stands where a type or an interface does, and
    // the report says what the term denotes instead.
    //
    if (Kind::contains(expectedClassifier))
    {
        StringBuilder whatWeGot;
        appendDescriptionOfCheckedTerm(context, whatWeGot, checkedTerm);
        reportTermWhereKindIsExpected(
            context,
            whatWeGot.produceString(),
            expectedClassifier,
            range);
        return;
    }

    // Any other expected classifier is a type, which classifies proper values. A term
    // that is no proper value is reported as what it denotes.
    //
    if (!isProperValue(checkedTerm))
    {
        StringBuilder whatWeGot;
        appendDescriptionOfCheckedTerm(context, whatWeGot, checkedTerm);
        diagnose(
            context,
            Diagnostics::ExpectedAValue{.whatWeGot = whatWeGot.produceString(), .location = range});
        return;
    }

    // A proper value of another type is reported with the two types.
    //
    StringBuilder expectedText;
    appendValue(expectedText, expectedClassifier);
    StringBuilder actualText;
    appendValue(actualText, checkedTerm->classifier);
    diagnose(
        context,
        Diagnostics::TypeMismatch{
            .expectedType = expectedText.produceString(),
            .actualType = actualText.produceString(),
            .expr = range});
}

// ## The Value of a Checked Term
//

/// Get the name of `rate` for a message, as in `link time`.
///
static const char* getNameOfRateForMessage(Rate rate)
{
    switch (rate)
    {
    case Rate::Compile:
        return "compile time";
    case Rate::Link:
        return "link time";
    }
    SLANG_UNREACHABLE("a rate has no name");
}

const Value* Checker::getValueOfTerm(
    const CheckContext& context,
    const BodyNode* checkedTerm,
    Rate expectedRate)
{
    const EvaluationOfExpr evaluation = evaluateExpr(context, checkedTerm, expectedRate);

    // An evaluation that gives a value calls for no report.
    //
    if (evaluation.kind == EvaluationOfExpr::Kind::Evaluated)
        return evaluation.value;

    // A diagnostic has reported the error that blocks the evaluation.
    //
    if (evaluation.kind == EvaluationOfExpr::Kind::BlockedByError)
        return m_values.getErrorValue();

    // Every other evaluation gives no value for a reason that no diagnostic has
    // reported, and we report that reason at the term. We take the range of the term
    // only here, because a term that the source text lacks has no token, and so no
    // range. Such a term checks as an error, which blocks its evaluation, so it does
    // not reach this point.
    //
    const SourceRange range = getRangeOfNode(*context.tree, checkedTerm->syntaxNode);
    switch (evaluation.kind)
    {
    case EvaluationOfExpr::Kind::IsKnownTooLate:
        diagnose(
            context,
            Diagnostics::ValueNotKnownAtRate{
                .rate = getNameOfRateForMessage(expectedRate),
                .expr = range});
        return m_values.getErrorValue();

    case EvaluationOfExpr::Kind::DividesByZero:
        diagnose(context, Diagnostics::DivideByZero{.location = range});
        return m_values.getErrorValue();

    case EvaluationOfExpr::Kind::NotSupported:
        diagnoseNotSupportedYet(context, evaluation.unsupportedConstruct, range);
        return m_values.getErrorValue();

    case EvaluationOfExpr::Kind::Evaluated:
    case EvaluationOfExpr::Kind::BlockedByError:
        break;
    }
    SLANG_UNREACHABLE("the evaluation calls for no report, or has no kind");
}

ValueRef<ProperType> Checker::checkAndGetValueOfProperTypeTerm(
    const CheckContext& context,
    const CSTTerm* term)
{
    // A term whose classifier is the kind of proper types has a proper type as its
    // value, and the error value, which `getValueOfTerm` gives for a term with an
    // error, stands in for one.
    //
    const BodyNode* checkedTerm = checkTerm(context, term, m_values.getKindOfProperTypes());
    return cast<ProperType>(getValueOfTerm(context, checkedTerm, Rate::Link));
}

ValueRef<Interface> Checker::checkAndGetValueOfInterfaceTerm(
    const CheckContext& context,
    const CSTTerm* term)
{
    // A term whose classifier is the kind of interfaces has the path to an interface as
    // its value, and the error value stands in for one.
    //
    const BodyNode* checkedTerm = checkTerm(context, term, m_values.getKindOfInterfaces());
    return cast<Interface>(getValueOfTerm(context, checkedTerm, Rate::Link));
}

const Value* Checker::getClassifierOfValue(const CheckContext& context, const Value* value)
{
    // The error value stands in for a value of any classifier, and for the classifier
    // of such a value.
    //
    if (isErrorValue(value))
        return value;

    // Most values store their classifier.
    //
    if (const Value* storedClassifier = getStoredClassifier(value))
        return storedClassifier;

    // A universe of values and the classifier of a generic declaration are the values
    // other than paths whose classifier we derive. The classifier of such a value is
    // the universe that holds the values of its level: `Universe(n + 1)` classifies
    // `Universe(n)`, which is a value of the level `n + 1`. A `FuncTypeParam` stores no
    // classifier either, and has none.
    //
    if (!Path::contains(value))
    {
        SLANG_ASSERT(!FuncTypeParam::contains(value));
        return m_values.getUniverse(value->level);
    }

    // The classifier of a path follows from the declaration that the path reaches. A
    // type with values of its own is a proper type, and an interface and a module each
    // have a classifier of their own.
    //
    if (ProperType::contains(value))
        return m_values.getKindOfProperTypes();
    if (InterfaceDeclContent::contains(value))
        return m_values.getKindOfInterfaces();
    if (ModuleDeclContent::contains(value))
        return m_values.getTypeOfModules();

    // A path to a generic declaration that states no generic arguments has a classifier
    // of its own, which classifies that path alone.
    //
    if (const DeclRef<GenericDeclContent> generic = as<GenericDeclContent>(value))
        return m_values.getGenericClassifier(generic);

    // The path to any other declaration that a term can denote, such as a function, a
    // variable or an enum case, has the type of the declaration as its classifier,
    // which the analysis `Signature` computes. The classifier of a witness is its
    // proposition, which `getPropositionOfWitness` gives.
    //
    SLANG_ASSERT(!isWitness(value));
    return getTypeOfReference(context, value);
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
        if (couldUnreadWhereClauseBeAboutType(context, typeOrModule))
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

const Value* Checker::specializeGenericAtPreparedArguments(
    const CheckContext& context,
    DeclRef<GenericDeclContent> generic,
    List<PreparedGenericArgument>& ioArguments,
    SourceRange range)
{
    // We ask whether the checker takes arguments for the declaration before we judge
    // them, so that a declaration for which it takes none gets that report alone.
    //
    const DeclBinding* bindingOfGeneric = getBindingOfPath(generic);
    if (!checkFitOfGenericArguments(context, bindingOfGeneric, ioArguments.getCount(), range))
        return m_values.getErrorValue();

    // Each argument must check against the classifier of the declared parameter that
    // takes it. A diagnostic has reported what keeps us from telling whether one does.
    //
    const JudgmentOfGenericArguments judgment =
        judgeGenericArguments(context, bindingOfGeneric, ioArguments);
    if (judgment.indexOfFirstWithoutValue != -1)
    {
        reportFirstGenericArgumentWithoutValue(context, bindingOfGeneric, ioArguments, judgment);
        return m_values.getErrorValue();
    }
    const ConstArrayView<const Value*> valuesOfArguments =
        makeConstArrayView(judgment.values.getBuffer(), judgment.values.getCount());

    // The reference also states a witness for each constraint of the declaration,
    // which the source text does not write.
    //
    const SpecializationOfGeneric specialization =
        specializeGenericAtArguments(context, generic, valuesOfArguments);
    switch (specialization.kind)
    {
    case SpecializationOfGeneric::Kind::Specialized:
        return normalizeReference(context, specialization.reference);

    case SpecializationOfGeneric::Kind::LacksWitness:
        reportUnmetConstraint(context, specialization.unmetConstraint, range);
        return m_values.getErrorValue();

    // A diagnostic has reported the error that keeps us from telling whether a
    // constraint holds.
    //
    case SpecializationOfGeneric::Kind::BlockedByError:
        return m_values.getErrorValue();

    case SpecializationOfGeneric::Kind::NotSupported:
        diagnoseNotSupportedYet(context, specialization.unsupportedConstruct, range);
        return m_values.getErrorValue();
    }
    SLANG_UNREACHABLE("a specialization has no kind");
}

void Checker::prepareGenericArguments(
    const CheckContext& context,
    const CSTGenericArgumentsClause* clause,
    List<PreparedGenericArgument>& outArguments)
{
    const auto& argumentNodes = clause->arguments;
    for (Index i = 0; i < argumentNodes.getCount(); i++)
    {
        auto positional = as<CSTPositionalArgument>(argumentNodes[i]);
        SLANG_ASSERT(positional);
        PreparedGenericArgument argument;
        argument.term = prepareTerm(context, positional->value);
        outArguments.add(_Move(argument));
    }
}

const Value* Checker::getClassifierOfDeclaredParam(
    const CheckContext& context,
    const DeclBinding* parameter)
{
    // A type parameter states no classifier: its syntax says that it stands for a type
    // that a variable can have. A value parameter states its type, which the analysis
    // `Signature` computes.
    //
    if (parameter->content->contentClass == DeclContentClass::GenericTypeParam)
        return m_values.getKindOfProperTypes();
    SLANG_ASSERT(parameter->content->contentClass == DeclContentClass::GenericValueParam);
    return requireFact(context.run, Analysis::Signature, parameter).value;
}

bool isJudgmentThatParamDoesNotAcceptArgument(const JudgmentOfGenericArgument& judgment)
{
    switch (judgment.kind)
    {
    case JudgmentOfGenericArgument::Kind::DoesNotCheck:
    case JudgmentOfGenericArgument::Kind::IsKnownTooLate:
        return true;

    case JudgmentOfGenericArgument::Kind::HasValue:
    case JudgmentOfGenericArgument::Kind::DividesByZero:
    case JudgmentOfGenericArgument::Kind::NotSupported:
    case JudgmentOfGenericArgument::Kind::BlockedByError:
        return false;
    }
    SLANG_UNREACHABLE("a judgment of a generic argument has no kind");
}

BodyNode* Checker::tryCheckGenericArgument(
    const CheckContext& context,
    PreparedGenericArgument& ioArgument,
    const Value* classifier)
{
    for (const PreparedGenericArgument::CheckAgainstClassifier& earlier : ioArgument.checks)
    {
        if (earlier.classifier == classifier)
            return earlier.checkedTerm;
    }

    // The result of a check that the argument does not pass keeps what the check has
    // reported, for the report that the argument does not check.
    //
    PreparedGenericArgument::CheckAgainstClassifier check;
    check.classifier = classifier;
    check.checkedTerm = tryCheckPreparedTerm(context, ioArgument.term, classifier, check.reports);
    BodyNode* checkedTerm = check.checkedTerm;
    ioArgument.checks.add(_Move(check));
    return checkedTerm;
}

/// Does `classifier`, the classifier of a generic parameter, state generic arguments?
///
static bool doesClassifierOfGenericParamStateGenericArguments(const Value* classifier)
{
    // The classifier of a type parameter is a kind. A kind is no path, and it states no
    // generic argument.
    //
    if (Kind::contains(classifier))
        return false;

    // The classifier of a value parameter is the type of the parameter, which is a
    // path.
    //
    return doesPathStateGenericArguments(classifier);
}

JudgmentOfGenericArgument Checker::judgeGenericArgument(
    const CheckContext& context,
    const DeclBinding* parameter,
    PreparedGenericArgument& ioArgument)
{
    // A diagnostic has reported an argument with an error, and we cannot tell whether
    // such an argument checks against a classifier.
    //
    const PreparedTerm& argument = ioArgument.term;
    JudgmentOfGenericArgument judgment;
    judgment.kind = JudgmentOfGenericArgument::Kind::BlockedByError;
    if (doesTermHaveError(argument))
        return judgment;

    // A diagnostic has reported a parameter whose classifier has an error, and we
    // cannot tell whether an argument checks against such a classifier.
    //
    const Value* classifier = getClassifierOfDeclaredParam(context, parameter);
    if (isErrorValue(classifier))
        return judgment;

    // The argument must check against the classifier. We check it in a universe, and
    // the argument keeps the report of a check that it does not pass: a judgment does
    // not report that a parameter does not accept its argument, because another
    // declaration with the same name can accept the argument.
    //
    // The classifier of the parameter is stated in terms of the generic parameters of
    // its declaration, and the classifier of the argument in terms of the code that
    // states the argument. The check can compare the two as they are only because
    // neither the kind of proper types nor a type that `getTypeOfGenericValueParam`
    // gives names a generic parameter.
    //
    SLANG_ASSERT(!doesClassifierOfGenericParamStateGenericArguments(classifier));
    const BodyNode* checkedTerm = tryCheckGenericArgument(context, ioArgument, classifier);
    if (!checkedTerm)
    {
        judgment.kind = JudgmentOfGenericArgument::Kind::DoesNotCheck;
        return judgment;
    }

    // The value of the argument is the value of its checked term, which must be known
    // at link time: every generic parameter takes its argument at that rate.
    //
    const EvaluationOfExpr evaluation = evaluateExpr(context, checkedTerm, Rate::Link);
    switch (evaluation.kind)
    {
    case EvaluationOfExpr::Kind::Evaluated:
        judgment.kind = JudgmentOfGenericArgument::Kind::HasValue;
        judgment.value = evaluation.value;
        return judgment;

    case EvaluationOfExpr::Kind::IsKnownTooLate:
        judgment.kind = JudgmentOfGenericArgument::Kind::IsKnownTooLate;
        return judgment;

    case EvaluationOfExpr::Kind::DividesByZero:
        judgment.kind = JudgmentOfGenericArgument::Kind::DividesByZero;
        return judgment;

    case EvaluationOfExpr::Kind::NotSupported:
        judgment.kind = JudgmentOfGenericArgument::Kind::NotSupported;
        judgment.unsupportedConstruct = evaluation.unsupportedConstruct;
        return judgment;

    case EvaluationOfExpr::Kind::BlockedByError:
        judgment.kind = JudgmentOfGenericArgument::Kind::BlockedByError;
        return judgment;
    }
    SLANG_UNREACHABLE("an evaluation of an expression has no kind");
}

/// Does a call of a function that performs the known operation `operation` divide by a
/// constant that is zero? `arguments` are the compile-time values of the arguments of
/// the call.
///
static bool doesKnownOperationDivideByZero(
    KnownOperation operation,
    ConstArrayView<const Value*> arguments)
{
    // A division and a remainder divide their first operand by their second.
    //
    switch (operation)
    {
    case KnownOperation::Divide:
    case KnownOperation::Remainder:
        break;

    default:
        return false;
    }
    const Value* divisor = arguments[1];
    if (!isValueOfClass(divisor, ValueClass::IntValue))
        return false;
    return getIntegerOfIntValue(divisor) == 0;
}

/// Is `expr`, or an expression beneath it, an `ErrorExpr`, which stands for an
/// expression with an error that a diagnostic has reported?
///
static bool doesExprHoldErrorExpr(const BodyNode* expr)
{
    if (expr->nodeClass == BodyNodeClass::ErrorExpr)
        return true;
    for (const BodyNode* child : expr->children)
    {
        if (doesExprHoldErrorExpr(child))
            return true;
    }
    return false;
}

/// Get the evaluation of `expr`, an expression that the checker does not evaluate yet.
/// `unsupportedConstruct` is a phrase for what the checker does not handle.
///
static EvaluationOfExpr getEvaluationOfUnsupportedExpr(
    const BodyNode* expr,
    const char* unsupportedConstruct)
{
    // A diagnostic has reported an expression with an error. The mistake of an
    // expression that holds one can be that error alone, so the expression gets no
    // report of its own.
    //
    EvaluationOfExpr evaluation;
    evaluation.kind = EvaluationOfExpr::Kind::BlockedByError;
    if (doesExprHoldErrorExpr(expr))
        return evaluation;
    evaluation.kind = EvaluationOfExpr::Kind::NotSupported;
    evaluation.unsupportedConstruct = unsupportedConstruct;
    return evaluation;
}

EvaluationOfExpr Checker::evaluateExpr(const CheckContext& context, const BodyNode* expr, Rate rate)
{
    // A diagnostic has reported an expression with an error. The mistake of an
    // expression that holds one can be that error alone, so we find nothing more about
    // the expression.
    //
    EvaluationOfExpr evaluation;
    evaluation.kind = EvaluationOfExpr::Kind::BlockedByError;
    if (doesExprHoldErrorExpr(expr))
        return evaluation;

    // An expression that reads something which is known only after the rate has no
    // value by that rate, whatever an evaluation of it would give.
    //
    if (!isExprKnownAtRate(context, expr, rate))
    {
        evaluation.kind = EvaluationOfExpr::Kind::IsKnownTooLate;
        return evaluation;
    }

    EvaluationsOfInitialValues evaluationsOfInitialValues;
    return evaluatePartOfExpr(context, expr, evaluationsOfInitialValues);
}

EvaluationOfExpr Checker::evaluatePartOfExpr(
    const CheckContext& context,
    const BodyNode* expr,
    EvaluationsOfInitialValues& ioEvaluationsOfInitialValues)
{
    // A diagnostic has reported the mistake of an expression with an error, and of an
    // expression whose type has one.
    //
    EvaluationOfExpr evaluation;
    evaluation.kind = EvaluationOfExpr::Kind::BlockedByError;
    if (doesValueHaveError(expr->classifier))
        return evaluation;
    switch (expr->nodeClass)
    {
    case BodyNodeClass::ErrorExpr:
        return evaluation;

    // A read of a place has the value that the place holds.
    //
    case BodyNodeClass::Read:
        return evaluatePartOfExpr(context, expr->children[0], ioEvaluationsOfInitialValues);

    case BodyNodeClass::ValueExpr:
        return evaluateValueExpr(context, expr, ioEvaluationsOfInitialValues);

    case BodyNodeClass::Call:
        return evaluateCallExpr(context, expr, ioEvaluationsOfInitialValues);

    default:
        break;
    }

    // We evaluate no expression of any other form yet.
    //
    return getEvaluationOfUnsupportedExpr(expr, "the evaluation of an expression of this form");
}

/// Evaluate `expr`, a `ValueExpr` whose classifier has no error, as a part of one
/// evaluation, as `evaluatePartOfExpr` does.
///
EvaluationOfExpr Checker::evaluateValueExpr(
    const CheckContext& context,
    const BodyNode* expr,
    EvaluationsOfInitialValues& ioEvaluationsOfInitialValues)
{
    // A `ValueExpr` holds a value that is no path, such as a constant or a tuple type,
    // or a reference to a declaration. A value that is no path is its own value.
    //
    EvaluationOfExpr evaluation;
    const Value* value = expr->value;
    if (!isValueOfClass(value, ValueClass::Path))
    {
        evaluation.kind = EvaluationOfExpr::Kind::Evaluated;
        evaluation.value = value;
        return evaluation;
    }

    // A reference to a declaration that is no variable is its own value as well: the
    // reference stands for what the declaration declares, as a reference to a type, to
    // a module, to a function, to an enum case or to a generic parameter does.
    //
    const DeclBinding* binding = getBindingOfPath(value);
    const DeclContentClass contentClass = getLeafContent(binding)->contentClass;
    if (!isContentClassOfVariable(contentClass))
    {
        evaluation.kind = EvaluationOfExpr::Kind::Evaluated;
        evaluation.value = value;
        return evaluation;
    }

    switch (contentClass)
    {
    // The value of a link-time constant is known when the program is linked, and no
    // value stands for it before that yet.
    //
    case DeclContentClass::LinkTimeConstant:
        return getEvaluationOfUnsupportedExpr(
            expr,
            "the evaluation of an expression that names a link-time constant");

    case DeclContentClass::CompileTimeConstant:
        break;

    // Any other variable holds a value that the program computes when it runs, and we
    // evaluate no reference to one.
    //
    default:
        return getEvaluationOfUnsupportedExpr(expr, "the evaluation of an expression of this form");
    }

    // The value of a compile-time constant is the value of its initial value, which is
    // stated in terms of the generic parameters of the declarations around the
    // constant. The reference states the arguments of those parameters. Constants that
    // are defined through each other are a cycle of facts, which the request for the
    // fact reports.
    //
    // The term that names a constant whose initial value is being computed is an error
    // term, so no expression that we evaluate names such a constant.
    //
    const AnalysisResult initializer = requireFact(context.run, Analysis::Initializer, binding);
    SLANG_ASSERT(!isResultOfNodeFactInProgress(initializer));
    const BodyNode* initialValue = initializer.node;
    if (!initialValue)
    {
        return getEvaluationOfUnsupportedExpr(
            expr,
            "the evaluation of a compile-time constant without an initial value");
    }

    // Several expressions of one evaluation can name one constant, and so can the
    // initial values of the constants that they name. We evaluate the initial value of
    // a constant once in an evaluation: evaluating it for each expression that names
    // the constant takes time that doubles with each constant in a chain such as `let b
    // = a + a; let c = b + b;`.
    //
    if (!ioEvaluationsOfInitialValues.tryGetValue(binding, evaluation))
    {
        evaluation = evaluatePartOfExpr(context, initialValue, ioEvaluationsOfInitialValues);
        ioEvaluationsOfInitialValues.add(binding, evaluation);
    }
    if (evaluation.kind != EvaluationOfExpr::Kind::Evaluated)
        return evaluation;
    evaluation.value = substituteArgumentsOfPath(context, evaluation.value, value);
    if (isErrorValue(evaluation.value))
        evaluation.kind = EvaluationOfExpr::Kind::BlockedByError;
    return evaluation;
}

/// Evaluate `expr`, a `Call` whose type has no error, as a part of one evaluation, as
/// `evaluatePartOfExpr` does.
///
EvaluationOfExpr Checker::evaluateCallExpr(
    const CheckContext& context,
    const BodyNode* expr,
    EvaluationsOfInitialValues& ioEvaluationsOfInitialValues)
{
    // The first expression beneath a call is its callee, which refers to one function.
    // We know what a function does only when it is a function of the core module that
    // states a known operation. No such function is called on an instance, so the other
    // expressions beneath the call are its arguments.
    //
    const Value* callee = expr->children[0]->value;
    const DeclBinding* function = getBindingOfPath(callee);
    const char* const unsupportedCall =
        "the evaluation of a call of a function other than an arithmetic operator of the "
        "type `Int`";
    KnownOperation operation = KnownOperation::None;
    if (isDeclarationOfCoreModule(function))
        operation = findKnownOperationOfFunction(function);
    if (operation == KnownOperation::None)
        return getEvaluationOfUnsupportedExpr(expr, unsupportedCall);

    // A function with a known operation is generic in the type of its operands and of
    // its result, and we evaluate a call of it only at the type `Int`: the evaluator
    // computes with the integers of that type alone. The evaluation gives a call at
    // another type, which the label of a `case` can hold when its subject has another
    // integer type, as not supported.
    //
    if (expr->classifier != getCoreType(CoreType::Int))
        return getEvaluationOfUnsupportedExpr(expr, unsupportedCall);

    List<const Value*> arguments;
    for (Index i = 1; i < expr->children.getCount(); i++)
    {
        const EvaluationOfExpr evaluationOfArgument =
            evaluatePartOfExpr(context, expr->children[i], ioEvaluationsOfInitialValues);
        if (evaluationOfArgument.kind != EvaluationOfExpr::Kind::Evaluated)
            return evaluationOfArgument;
        arguments.add(evaluationOfArgument.value);
    }
    const ConstArrayView<const Value*> viewOfArguments =
        makeConstArrayView(arguments.getBuffer(), arguments.getCount());

    // A division by zero has no value, whatever it divides, so the call is a mistake
    // even when its first argument is not known yet. The value table would keep such a
    // call as a stuck call.
    //
    EvaluationOfExpr evaluation;
    if (doesKnownOperationDivideByZero(operation, viewOfArguments))
    {
        evaluation.kind = EvaluationOfExpr::Kind::DividesByZero;
        return evaluation;
    }
    evaluation.kind = EvaluationOfExpr::Kind::Evaluated;
    evaluation.value = m_values.getCallValue(expr->classifier, callee, viewOfArguments);
    return evaluation;
}

/// Is the value of a variable whose declaration has the content class `contentClass`
/// known at the rate `rate` or earlier?
///
static bool isVariableKnownAtRate(DeclContentClass contentClass, Rate rate)
{
    switch (contentClass)
    {
    // A constant that a `let` with the rate `Compile` declares outside a function body
    // is known at every rate that code can require.
    //
    case DeclContentClass::CompileTimeConstant:
        return true;

    // A constant that a `let` with the rate `Link` declares outside a function body is
    // known at link time, and not before.
    //
    case DeclContentClass::LinkTimeConstant:
        return rate == Rate::Link;

    // The value of any other variable is known only when the program runs. A variable
    // that a statement declares is among them: we infer no rate, and the check of a
    // statement does not read its modifiers yet.
    //
    default:
        return false;
    }
}

bool Checker::isExprKnownAtRate(const CheckContext& context, const BodyNode* expr, Rate rate)
{
    // A diagnostic has reported an expression with an error, which rules nothing out.
    //
    if (expr->nodeClass == BodyNodeClass::ErrorExpr)
        return true;

    // A `ValueExpr` holds a value that is no path, such as a constant or a tuple type,
    // or a reference to a declaration. A reference to a declaration that is no variable
    // is known at every rate: it stands for what the declaration declares, as a
    // reference to a type, to a function, to an enum case or to a generic parameter
    // does.
    //
    if (expr->nodeClass == BodyNodeClass::ValueExpr)
    {
        if (!isValueOfClass(expr->value, ValueClass::Path))
            return true;
        const DeclContentClass contentClass =
            getLeafContent(getBindingOfPath(expr->value))->contentClass;
        if (!isContentClassOfVariable(contentClass))
            return true;
        return isVariableKnownAtRate(contentClass, rate);
    }

    // A `DefaultValue` stands for the default value of its parameter, which the
    // `Initializer` fact of the parameter holds. The call that the node is an argument
    // of has asked for that fact, and is an error term when the fact was in progress
    // then, so the fact is there, and the default values that we follow here do not
    // lead back to one another.
    //
    if (expr->nodeClass == BodyNodeClass::DefaultValue)
    {
        const AnalysisResult initializer =
            requireFact(context.run, Analysis::Initializer, expr->binding);
        SLANG_ASSERT(!isResultOfNodeFactInProgress(initializer));
        SLANG_ASSERT(initializer.node);
        return isExprKnownAtRate(context, initializer.node, rate);
    }

    // Any other expression is known when each expression that it computes its value
    // from is. We take an expression without such a part to read something of the
    // running program, as `this` does. That is the cautious answer for a form of
    // expression that is added later, and for an expression that reads nothing, as the
    // empty tuple does: its type is no type that a generic value parameter has.
    //
    if (expr->children.getCount() == 0)
        return false;
    for (const BodyNode* child : expr->children)
    {
        if (!isExprKnownAtRate(context, child, rate))
            return false;
    }
    return true;
}

/// Commit what the check of `ioArgument`, a prepared generic argument, against
/// `classifier` has reported. `ioArgument` must hold the result of such a check, and
/// the check must have reported something that no call of this function has committed
/// yet.
///
static void commitReportsOfCheckOfGenericArgument(
    const CheckContext& context,
    PreparedGenericArgument& ioArgument,
    const Value* classifier)
{
    for (PreparedGenericArgument::CheckAgainstClassifier& check : ioArgument.checks)
    {
        if (check.classifier != classifier)
            continue;
        SLANG_ASSERT(check.reports.diagnostics.getCount() != 0);
        commitContentsOfUniverse(context, check.reports);
        return;
    }
    SLANG_UNREACHABLE("a generic argument without a check against the classifier");
}

void Checker::reportGenericArgumentWithoutValue(
    const CheckContext& context,
    const DeclBinding* parameter,
    PreparedGenericArgument& ioArgument,
    const JudgmentOfGenericArgument& judgment)
{
    const SourceRange range = getRangeOfNode(*context.tree, ioArgument.term.syntax);
    switch (judgment.kind)
    {
    case JudgmentOfGenericArgument::Kind::HasValue:
        SLANG_UNREACHABLE("a report about a generic argument that has a value");

    case JudgmentOfGenericArgument::Kind::BlockedByError:
        return;

    case JudgmentOfGenericArgument::Kind::NotSupported:
        diagnoseNotSupportedYet(context, judgment.unsupportedConstruct, range);
        return;

    // The judgment comes from a check of the argument in a universe, and the argument
    // holds what that check has reported: why the argument does not check, with a
    // report for each element of a tuple that does not. We commit it.
    //
    case JudgmentOfGenericArgument::Kind::DoesNotCheck:
        commitReportsOfCheckOfGenericArgument(
            context,
            ioArgument,
            getClassifierOfDeclaredParam(context, parameter));
        return;

    case JudgmentOfGenericArgument::Kind::IsKnownTooLate:
        diagnose(
            context,
            Diagnostics::ValueNotKnownAtRate{
                .rate = getNameOfRateForMessage(Rate::Link),
                .expr = range});
        return;

    case JudgmentOfGenericArgument::Kind::DividesByZero:
        diagnose(context, Diagnostics::DivideByZero{.location = range});
        return;
    }
    SLANG_UNREACHABLE("a judgment of a generic argument has no kind");
}

JudgmentOfGenericArguments Checker::judgeGenericArguments(
    const CheckContext& context,
    const DeclBinding* generic,
    List<PreparedGenericArgument>& ioArguments)
{
    const ConstArrayView<const DeclBinding*> parameters =
        getDeclaredParamsOfGeneric(generic->content);
    SLANG_ASSERT(ioArguments.getCount() <= parameters.getCount());
    JudgmentOfGenericArguments judgment;
    judgment.judgmentOfFirstWithoutValue.kind = JudgmentOfGenericArgument::Kind::HasValue;
    for (Index i = 0; i < ioArguments.getCount(); i++)
    {
        const JudgmentOfGenericArgument judgmentOfArgument =
            judgeGenericArgument(context, parameters[i], ioArguments[i]);
        if (judgmentOfArgument.kind == JudgmentOfGenericArgument::Kind::HasValue)
        {
            judgment.values.add(judgmentOfArgument.value);
            continue;
        }
        judgment.indexOfFirstWithoutValue = i;
        judgment.judgmentOfFirstWithoutValue = judgmentOfArgument;
        judgment.values.clear();
        break;
    }
    return judgment;
}

void Checker::reportFirstGenericArgumentWithoutValue(
    const CheckContext& context,
    const DeclBinding* generic,
    List<PreparedGenericArgument>& ioArguments,
    const JudgmentOfGenericArguments& judgment)
{
    const Index index = judgment.indexOfFirstWithoutValue;
    SLANG_ASSERT(index != -1);
    reportGenericArgumentWithoutValue(
        context,
        getDeclaredParamsOfGeneric(generic->content)[index],
        ioArguments[index],
        judgment.judgmentOfFirstWithoutValue);
}

bool Checker::checkThatCheckerTakesGenericArgumentsFor(
    const CheckContext& context,
    const DeclBinding* generic,
    SourceRange range)
{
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
        return true;
    }
    SLANG_UNREACHABLE("an obstacle to generic arguments has no kind");
}

bool Checker::checkFitOfGenericArguments(
    const CheckContext& context,
    const DeclBinding* generic,
    Index argumentCount,
    SourceRange range)
{
    // A count that the declaration does not take is a mistake of the program, whatever
    // the checker supports, so we report it first.
    //
    const FitOfGenericArgumentCount fitOfCount =
        getFitOfGenericArgumentCount(generic, argumentCount);
    if (fitOfCount == FitOfGenericArgumentCount::WrongCount)
    {
        reportWrongCountOfGenericArguments(context, generic, argumentCount, range);
        return false;
    }
    if (!checkThatCheckerTakesGenericArgumentsFor(context, generic, range))
        return false;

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
    const PreparedTerm& base)
{
    // The type `T[N]` is the struct `Array` of the core module at the generic
    // arguments `T` and `N`, so the term must state exactly one element count. The
    // language also has the type `T[]`, of an array whose type does not state how
    // many elements it has, which we do not handle yet.
    //
    const auto& argumentNodes = term->arguments->arguments;
    const SourceRange range = getRangeOfNode(*context.tree, term);
    if (argumentNodes.getCount() == 0)
    {
        diagnoseNotSupportedYet(context, "an array type that states no element count", range);
        return m_values.getErrorValue();
    }
    if (argumentNodes.getCount() > 1)
    {
        diagnose(context, Diagnostics::MultiDimensionalArrayNotSupported{.expr = range});
        return m_values.getErrorValue();
    }

    auto positional = as<CSTPositionalArgument>(argumentNodes[0]);
    SLANG_ASSERT(positional);
    return getArrayTypeAtPreparedArguments(
        context,
        base,
        prepareTerm(context, positional->value),
        range);
}

const Value* Checker::getArrayTypeAtPreparedArguments(
    const CheckContext& context,
    const PreparedTerm& elementType,
    const PreparedTerm& elementCount,
    SourceRange range)
{
    // The element type and the element count are the two generic arguments of the
    // struct, and the rules for the generic arguments of any declaration judge them.
    //
    List<PreparedGenericArgument> arguments;
    PreparedGenericArgument argumentOfElementType;
    argumentOfElementType.term = elementType;
    arguments.add(_Move(argumentOfElementType));
    PreparedGenericArgument argumentOfElementCount;
    argumentOfElementCount.term = elementCount;
    arguments.add(_Move(argumentOfElementCount));
    return specializeGenericAtPreparedArguments(context, getArrayStruct(), arguments, range);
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

const Value* Checker::getVectorTypeAt(
    const CheckContext& context,
    const Value* elementType,
    Index elementCount)
{
    // The struct `Vector` states no constraint, as the struct `Array` states none, so
    // nothing keeps it from having a reference at these generic arguments.
    //
    const Value* arguments[] = {
        elementType,
        m_values.getIntValue(getCoreType(CoreType::Int), int64_t(elementCount))};
    const SpecializationOfGeneric specialization = specializeGenericAtArguments(
        context,
        cast<GenericDeclContent>(getCoreDeclaration(CoreType::Vector)),
        makeConstArrayView(arguments, 2));
    SLANG_ASSERT(specialization.kind == SpecializationOfGeneric::Kind::Specialized);
    return specialization.reference;
}

bool Checker::isTypeOfCoreType(const Value* type, CoreType coreType)
{
    return SlangRemastered::isTypeOfCoreType(getBindingOfCoreModule(), type, coreType);
}

bool Checker::tryGetScalarCoreTypeOfType(const Value* type, CoreType& outCoreType)
{
    // A type that is no core type, such as a struct of the program, is no scalar type.
    //
    CoreType coreType = CoreType::Count;
    if (!tryGetCoreTypeOfType(getBindingOfCoreModule(), type, coreType))
        return false;

    // Some core types are not scalar, as `Array` is not.
    //
    if (!isScalarCoreType(coreType))
        return false;
    outCoreType = coreType;
    return true;
}

bool Checker::isIntegerType(const Value* type)
{
    // Every integer type is a scalar core type.
    //
    CoreType coreType = CoreType::Count;
    if (!tryGetScalarCoreTypeOfType(type, coreType))
        return false;
    return isIntegerSort(getSortOfScalarCoreType(coreType));
}

bool Checker::isArrayType(const Value* type)
{
    return isTypeOfCoreType(type, CoreType::Array);
}

bool Checker::isStructuredBufferType(const Value* type)
{
    // The two core types of structured buffers differ in whether a program can write
    // the elements, and a type of either is a structured buffer type.
    //
    if (isTypeOfCoreType(type, CoreType::StructuredBuffer))
        return true;
    return isTypeOfCoreType(type, CoreType::RWStructuredBuffer);
}

bool Checker::doesTypeHaveBuiltInSubscript(const Value* type)
{
    // The compiler knows the elements of a value of each of these types, so none of
    // them declares a subscript in the core module.
    //
    if (isArrayType(type))
        return true;
    if (isTypeOfCoreType(type, CoreType::Vector))
        return true;
    return isStructuredBufferType(type);
}

/// Check the parts of the function type term `term`, and get the function type that the
/// term denotes. A part with an error is the error value in that function type.
///
const Value* Checker::checkAndGetValueOfFunctionTypeTerm(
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
    ValueRef<ProperType> errorType;
    if (const CSTThrowsClause* throwsClause = findThrowsClause(term->effects))
        errorType = checkAndGetValueOfProperTypeTerm(context, throwsClause->errorType);

    const ValueRef<ProperType> resultType =
        checkAndGetValueOfProperTypeTerm(context, term->resultType);
    return m_values.getFuncType(
        makeConstArrayView(params.getBuffer(), params.getCount()),
        resultType,
        errorType);
}

/// Check `term` as the type of a parameter of a function type, and set
/// `outPassingMode` to the passing mode that the term states before the type.
///
ValueRef<ProperType> Checker::checkParameterTypeTerm(
    const CheckContext& context,
    const CSTTerm* term,
    PassingMode& outPassingMode)
{
    return checkAndGetValueOfProperTypeTerm(
        context,
        takePassingModeOffTerm(*context.tree, term, outPassingMode));
}

const Value* Checker::getReferenceFromInside(
    const CheckContext& context,
    const DeclBinding* binding)
{
    // The normal form of a reference is direct for a module, for a declaration
    // directly in the scope of a module, and for a parameter of any kind. Every other
    // declaration is a member of a declaration, and its reference goes through the
    // self reference of that declaration. A module stands in no scope.
    //
    const Value* directReference = m_values.getDirectDeclRef(binding);
    const Scope* scope = binding->scope;
    if (!scope)
        return directReference;

    // A local variable has a direct reference as well: it is declared in no
    // declaration that a reference could go through.
    //
    if (binding->content->contentClass == DeclContentClass::LocalBinding)
        return directReference;

    // A declaration in the scope of a module can be a type alias, and the normal form
    // of a reference to a type alias is the type of the alias.
    //
    const DeclContent* owner = scope->owner;
    if (owner->contentClass == DeclContentClass::Module)
        return normalizeReference(context, directReference);

    // A parameter is no type alias, so the direct reference to it is in normal form.
    //
    if (scope == owner->parameterScope)
        return directReference;

    // Only a declaration with a scope of members owns a member, and a type alias has
    // no such scope, so the self reference of the owner is a path.
    //
    const Value* base = getSelfReference(context, owner->binding);
    SLANG_ASSERT(isValueOfClass(base, ValueClass::Path));
    return normalizeReference(context, m_values.getStaticMemberRef(base, binding));
}

const Value* Checker::getSelfReference(const CheckContext& context, const DeclBinding* binding)
{
    // The reference to a type alias whose type has an error is the error value, which
    // is then the self reference as well.
    //
    const Value* reference = getReferenceFromInside(context, binding);
    if (isErrorValue(reference))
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
    // - A term reaches a requirement through a witness that
    //   `findMembersThroughWitnesses` gives, and that function passes over a witness
    //   whose proposition is the error value.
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
    //   proposition. `getWitnessFromInsideStatingDeclaration` builds again, in the
    //   terms of the stating declaration, a reference that came about in one of those
    //   two ways.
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
    if (TypeAliasDeclContent::contains(path))
        return getTypeOfReference(context, path);
    return path;
}

} // namespace SlangRemastered
