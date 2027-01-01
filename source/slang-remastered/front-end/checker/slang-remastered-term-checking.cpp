// slang-remastered-term-checking.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"
#include "slang-remastered/front-end/checker/slang-remastered-lookup.h"

//
// # Checking Terms
//
// This file implements the rules for a term of which a *static value* is expected: a
// value that the term denotes by itself, and that the front end therefore knows without
// evaluating an expression, such as a type, a module, a reference to a declaration, or
// the constant of a literal. The name has nothing to do with the modifier `static`. The
// grammar has one syntax for expressions and for types, and one function gives a term
// its meaning wherever it stands: `prepareTerm`, in `slang-remastered-expressions.cpp`.
// The functions of this file finish a prepared term where the language expects a type,
// an interface or a generic argument:
//
// - `checkTypeTerm` checks a term of which a proper type is expected, as the type of a
//   variable is. A tuple is a tuple type there, and any other term must have a proper
//   type as its static value.
// - `getStaticValueOfTermWhereInterfaceIsExpected` gives the static value of a term of
//   which an interface is expected, as it is of a base, and leaves the test for an
//   interface to its caller.
// - `judgeGenericArgument` checks a generic argument against the classifier of the
//   declared parameter that takes it: a type is expected of the argument of a type
//   parameter, and an expression of the type of the parameter, whose value is known at
//   link time, of the argument of a value parameter.
// - `findStaticValueOfTerm` says which static value a prepared term has, and the
//   three functions above share it. A term such as a call has no static value.
//
// The value of the argument of a value parameter is the compile-time value of a checked
// expression, which `evaluateExpr` computes. It is the one function that evaluates an
// expression: it computes a call of a function of the core module that states a known
// operation, and it follows a compile-time constant to its initial value. The value of
// such a call is a stuck call, which is a value of its own that `hir.md` describes,
// when an argument is not known yet or the operation gives no value for the arguments.
// The function evaluates no call of any other function.
//
// The file also holds what `prepareTerm` needs in order to give a name its meaning:
//
// - Two kinds of name get their meaning before the lookup, because no declaration
//   around the term gives it: `findTypeThatNameThisDenotes` gives the name `This` the
//   type of the declaration around the term, and
//   `findRequirementOfBaseThatNameDenotes` gives a name inside an interface the
//   requirement of a base of the interface.
// - `getReferenceFromInside`, `getReferenceToMember` and `normalizeReference` build
//   the reference to a declaration in its one normal form, so that two terms that name
//   one declaration give one value.
//
// One mistake in the source text gives one diagnostic. Each function of this file that
// returns the value that a term denotes therefore returns the error value for a term
// that has an error, after it has reported the error, and reports nothing about a term
// whose part has an error. `findStaticValueOfTerm`, `judgeGenericArgument` and
// `evaluateExpr` report nothing themselves: each says in its result that an error
// blocks it, and its caller then reports nothing either.
//
// A term with generic arguments, as in `Box<Int>`, denotes what a generic declaration
// wraps, at those arguments. `specializeStaticValue` builds the reference for a term
// that names one declaration, once `checkFitOfGenericArguments` has said that the
// checker takes the arguments for the declaration, and `judgeGenericArguments` has
// found a value for each argument. The reference also states a witness for each
// constraint of the declaration, which `specializeGenericAtArguments` finds, and the
// term has an error when a constraint does not hold for the arguments. Code inside a
// generic declaration reaches the declaration at its own generic parameters, without
// stating arguments: `getSelfReference` builds that reference, so a member `x` of
// `struct Box<T>` is `Box<T>.x` for the code of the struct. Other code reaches the
// member as `Box<Int>.x`, and `getTypeOfReference` gives its type there: the type of
// `x` with `Int` substituted for `T`.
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
// the self witness of the interface, and `prepareNameWithoutGenericArguments` builds
// that reference for the name of an associated type.
//

namespace SlangRemastered
{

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
    return checkPreparedTypeTerm(context, prepareTerm(context, term));
}

/// Is `value`, the static value of a term, a constant, as the static value of a literal
/// is?
///
/// A static value of the level 0 is a value of the program, and the static value of a
/// term is then a constant or a path, which is the reference to a declaration. No term
/// has a stuck call as its static value: only `Checker::evaluateExpr` gives one.
///
static bool isStaticValueOfTermConstant(const Value* value)
{
    if (value->level != 0)
        return false;
    return !isValueOfClass(value, ValueClass::Path);
}

/// Append to `builder` what a term with the static value `value` denotes, for a report
/// that the term was expected to denote something else.
///
static void appendDescriptionOfStaticValueOfTerm(StringBuilder& builder, const Value* value)
{
    // The static value of a term is a constant only when the term is an expression that
    // states the constant, as a literal is. The report therefore calls such a term an
    // expression, as it does a term without a static value.
    //
    if (isStaticValueOfTermConstant(value))
    {
        builder << "an expression";
        return;
    }
    appendDescriptionOfValue(builder, value);
}

const Value* Checker::checkPreparedTypeTerm(
    const CheckContext& context,
    const PreparedTerm& prepared)
{
    // A tuple of which a type is expected is a tuple type, and a type is expected of
    // each of its elements.
    //
    // We check each element before we look at the result of any, so that each element
    // that is no type gets a report of its own. A tuple with such an element denotes no
    // type.
    //
    if (prepared.kind == PreparedTerm::Kind::Tuple)
    {
        List<const Value*> elementTypes;
        bool isEachElementType = true;
        for (const PreparedTerm& element : prepared.elements)
        {
            const Value* elementType = checkPreparedTypeTerm(context, element);
            if (isValueOfClass(elementType, ValueClass::ErrorValue))
                isEachElementType = false;
            elementTypes.add(elementType);
        }
        if (!isEachElementType)
            return m_values.getErrorValue();
        return m_values.getTupleType(
            makeConstArrayView(elementTypes.getBuffer(), elementTypes.getCount()));
    }

    // Any other term denotes a type when its static value is one. The error value
    // stands in for a proper type, so a term with an error gets no second report.
    //
    const Value* value = findStaticValueOfTerm(prepared);
    if (!value)
    {
        reportTermThatIsOverloadSetOrExpression(context, prepared);
        return m_values.getErrorValue();
    }
    if (isProperType(value))
        return value;

    StringBuilder whatWeGot;
    appendDescriptionOfStaticValueOfTerm(whatWeGot, value);
    diagnose(
        context,
        Diagnostics::ExpectedAType{
            .whatWeGot = whatWeGot.produceString(),
            .expr = getRangeOfNode(*context.tree, prepared.syntax)});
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

const Value* Checker::findStaticValueOfTerm(const PreparedTerm& prepared)
{
    switch (prepared.kind)
    {
    case PreparedTerm::Kind::Error:
        return m_values.getErrorValue();

    case PreparedTerm::Kind::StaticValue:
    case PreparedTerm::Kind::Literal:
        return prepared.value;

    // A `ValueExpr` is the expression of a value or of a place that a reference to a
    // declaration, or a constant, denotes by itself. Any other expression computes
    // its value when the program runs.
    //
    case PreparedTerm::Kind::Value:
    case PreparedTerm::Kind::Place:
        if (prepared.expr->nodeClass != BodyNodeClass::ValueExpr)
            return nullptr;
        return prepared.expr->value;

    // Only a call, with its arguments, can choose among several functions with one
    // name. A term that leaves its one function partially specialized denotes the
    // function at generic arguments that only a call gives it, and no value stands for
    // that yet. The reference to the generic declaration stands for it here, which
    // tells a caller that the term names a function and no type.
    //
    case PreparedTerm::Kind::OverloadSet:
        if (prepared.candidates.getCount() != 1)
            return nullptr;
        return prepared.candidates[0].reference;

    // A tuple of types is a tuple type. A tuple of values of the program has no static
    // value, because no value stands for a tuple of constants yet. A tuple with an
    // element that has an error is a term with an error.
    //
    case PreparedTerm::Kind::Tuple:
        {
            if (doesTermHaveError(prepared))
                return m_values.getErrorValue();
            List<const Value*> elementTypes;
            for (const PreparedTerm& element : prepared.elements)
            {
                const Value* elementType = findStaticValueOfTerm(element);
                if (!elementType)
                    return nullptr;
                if (!isProperType(elementType))
                    return nullptr;
                elementTypes.add(elementType);
            }
            return m_values.getTupleType(
                makeConstArrayView(elementTypes.getBuffer(), elementTypes.getCount()));
        }

    // The result of a call is computed when the program runs.
    //
    case PreparedTerm::Kind::PendingCall:
        return nullptr;
    }
    SLANG_UNREACHABLE("a prepared term has no kind");
}

void Checker::reportTermThatIsOverloadSetOrExpression(
    const CheckContext& context,
    const PreparedTerm& prepared)
{
    // Several functions have the name of an overload set without a static value. Only a
    // call, with its arguments, can choose among overloaded declarations, and the term
    // is not the callee of a call.
    //
    const SourceRange range = getRangeOfNode(*context.tree, prepared.syntax);
    if (prepared.kind == PreparedTerm::Kind::OverloadSet)
    {
        diagnose(
            context,
            Diagnostics::AmbiguousReference{.name = prepared.name, .location = range});
        return;
    }

    // Any other term is an expression: it computes a value when the program runs, or it
    // states a constant.
    //
    diagnose(context, Diagnostics::ExpectedAType{.whatWeGot = "an expression", .expr = range});
}

const Value* Checker::getStaticValueOfTermWhereInterfaceIsExpected(
    const CheckContext& context,
    const CSTTerm* term)
{
    // A tuple is a tuple type here, as it is where a type is expected, so that each
    // element that is no type gets a report of its own.
    //
    const PreparedTerm prepared = prepareTerm(context, term);
    if (prepared.kind == PreparedTerm::Kind::Tuple)
        return checkPreparedTypeTerm(context, prepared);

    // A term without a static value computes a value when the program runs, and a
    // constant is a value of the program as well. Neither can be an interface, and one
    // report says so for both.
    //
    const Value* value = findStaticValueOfTerm(prepared);
    if (!value || isStaticValueOfTermConstant(value))
    {
        reportTermThatIsOverloadSetOrExpression(context, prepared);
        return m_values.getErrorValue();
    }
    return value;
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

    // Each argument must check against the classifier of the declared parameter that
    // takes it. A diagnostic has reported what keeps us from telling whether one does.
    //
    List<PreparedGenericArgument> arguments;
    prepareGenericArguments(context, clause, arguments);
    const JudgmentOfGenericArguments judgment = judgeGenericArguments(context, generic, arguments);
    if (judgment.indexOfFirstWithoutValue != -1)
    {
        reportFirstGenericArgumentWithoutValue(context, generic, arguments, judgment);
        return m_values.getErrorValue();
    }
    const ConstArrayView<const Value*> argumentsOfClause =
        makeConstArrayView(judgment.values.getBuffer(), judgment.values.getCount());

    // The struct `Array` at its generic arguments is an array type, whose second
    // generic argument is the element count.
    //
    if (value == getArrayStruct())
    {
        const SourceRange rangeOfElementCount = getRangeOfNode(*context.tree, clause->arguments[1]);
        if (!checkElementCountOfArrayType(context, argumentsOfClause[1], rangeOfElementCount))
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
        outArguments.add(argument);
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
    case JudgmentOfGenericArgument::Kind::DenotesNoType:
    case JudgmentOfGenericArgument::Kind::IsNoValue:
    case JudgmentOfGenericArgument::Kind::HasAnotherType:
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

/// Is `classifier`, the classifier of a declared parameter, a type, as the classifier
/// of a value parameter is, and no kind?
///
static bool isClassifierType(const Value* classifier)
{
    // A type is a value of the level 1.
    //
    return classifier->level == 1;
}

JudgmentOfGenericArgument Checker::judgeGenericArgument(
    const CheckContext& context,
    const DeclBinding* parameter,
    PreparedGenericArgument& ioArgument)
{
    // A diagnostic has reported an argument with an error, and a parameter whose
    // classifier has one, and we cannot tell whether the one checks against the other.
    //
    const PreparedTerm& argument = ioArgument.term;
    JudgmentOfGenericArgument judgment;
    judgment.kind = JudgmentOfGenericArgument::Kind::BlockedByError;
    const Value* classifier = getClassifierOfDeclaredParam(context, parameter);
    if (doesTermHaveError(argument) || isValueOfClass(classifier, ValueClass::ErrorValue))
        return judgment;

    // A classifier that is a type classifies values of the program.
    //
    if (isClassifierType(classifier))
        return judgeGenericArgumentAgainstType(context, classifier, ioArgument);

    // The one kind that a declared parameter can have as its classifier is the kind of
    // proper types, which classifies the types that a variable can have. A tuple of
    // types is the tuple type of its elements there.
    //
    SLANG_ASSERT(classifier == m_values.getKindOfProperTypes());
    const Value* type = findStaticValueOfTerm(argument);
    if (!type || !isProperType(type))
    {
        judgment.kind = JudgmentOfGenericArgument::Kind::DenotesNoType;
        return judgment;
    }

    // A type with an error has been reported where the term was prepared.
    //
    if (doesTypeHaveError(type))
        return judgment;
    judgment.kind = JudgmentOfGenericArgument::Kind::HasValue;
    judgment.value = type;
    return judgment;
}

/// Judge, as the documentation of `judgeGenericArgument` describes, whether
/// `ioArgument` checks against `type`. `ioArgument` is a prepared generic argument
/// without an error, and `type` is the classifier of a value parameter, which has no
/// error either.
///
JudgmentOfGenericArgument Checker::judgeGenericArgumentAgainstType(
    const CheckContext& context,
    const Value* type,
    PreparedGenericArgument& ioArgument)
{
    const PreparedTerm& argument = ioArgument.term;
    JudgmentOfGenericArgument judgment;
    switch (argument.kind)
    {
    // A term that denotes a type, a module or a generic declaration, or that names
    // functions, is no expression.
    //
    case PreparedTerm::Kind::StaticValue:
    case PreparedTerm::Kind::OverloadSet:
        judgment.kind = JudgmentOfGenericArgument::Kind::IsNoValue;
        return judgment;

    // A tuple of types is a type, and any other tuple is a value of a tuple type, which
    // is no type that a value parameter can have.
    //
    case PreparedTerm::Kind::Tuple:
        judgment.kind = findStaticValueOfTerm(argument)
                            ? JudgmentOfGenericArgument::Kind::IsNoValue
                            : JudgmentOfGenericArgument::Kind::HasAnotherType;
        return judgment;

    default:
        break;
    }

    // The argument must be an expression that a parameter of a function would take if
    // it had the type `type`. The type of the value parameter is stated in terms of the
    // generic parameters of its declaration, and the type of the argument in terms of
    // the code that states the argument. We can compare the two as they are only
    // because `getTypeOfGenericValueParam` gives no type that names a generic
    // parameter.
    //
    SLANG_ASSERT(!doesPathStateGenericArguments(type));
    if (!canPass(context, argument, type, PassingMode::In))
    {
        judgment.kind = JudgmentOfGenericArgument::Kind::HasAnotherType;
        return judgment;
    }

    // The value of the argument must be known at link time: every generic parameter
    // takes its argument at that rate.
    //
    if (!isTermKnownAtLinkTime(context, argument))
    {
        judgment.kind = JudgmentOfGenericArgument::Kind::IsKnownTooLate;
        return judgment;
    }

    // We check the argument as a value of the type, as the argument of a call is
    // checked against the type of its parameter, unless an earlier judgment against the
    // same type has stored the checked expression in `ioArgument`. A literal and a call
    // that waits for a type take the type of the parameter there.
    //
    BodyNode* expr = nullptr;
    for (const PreparedGenericArgument::ExprOfType& exprOfType : ioArgument.exprsOfTypes)
    {
        if (exprOfType.type == type)
            expr = exprOfType.expr;
    }
    if (!expr)
    {
        expr = checkTerm(context, argument, type);
        ioArgument.exprsOfTypes.add(PreparedGenericArgument::ExprOfType{type, expr});
    }

    // The value of the argument is the value of that expression.
    //
    const EvaluationOfExpr evaluation = evaluateExpr(context, expr);
    switch (evaluation.kind)
    {
    case EvaluationOfExpr::Kind::Evaluated:
        judgment.kind = JudgmentOfGenericArgument::Kind::HasValue;
        judgment.value = evaluation.value;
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

EvaluationOfExpr Checker::evaluateExpr(const CheckContext& context, const BodyNode* expr)
{
    EvaluationsOfInitialValues evaluationsOfInitialValues;
    return evaluateExpr(context, expr, evaluationsOfInitialValues);
}

/// Evaluate `expr`, as the other `evaluateExpr` does, as a part of one evaluation.
/// `ioEvaluationsOfInitialValues` holds what that evaluation has found so far for the
/// initial values of compile-time constants.
///
EvaluationOfExpr Checker::evaluateExpr(
    const CheckContext& context,
    const BodyNode* expr,
    EvaluationsOfInitialValues& ioEvaluationsOfInitialValues)
{
    // A diagnostic has reported the mistake of an expression with an error, and of an
    // expression whose type has one.
    //
    EvaluationOfExpr evaluation;
    evaluation.kind = EvaluationOfExpr::Kind::BlockedByError;
    if (doesTypeHaveError(expr->type))
        return evaluation;
    switch (expr->nodeClass)
    {
    case BodyNodeClass::ErrorExpr:
        return evaluation;

    // A read of a place has the value that the place holds.
    //
    case BodyNodeClass::Read:
        return evaluateExpr(context, expr->children[0], ioEvaluationsOfInitialValues);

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

/// Evaluate `expr`, a `ValueExpr` whose type has no error, as a part of one evaluation,
/// as `evaluateExpr` does.
///
EvaluationOfExpr Checker::evaluateValueExpr(
    const CheckContext& context,
    const BodyNode* expr,
    EvaluationsOfInitialValues& ioEvaluationsOfInitialValues)
{
    // A `ValueExpr` holds a constant, or a reference to a declaration.
    //
    EvaluationOfExpr evaluation;
    const Value* value = expr->value;
    if (!isValueOfClass(value, ValueClass::Path))
    {
        evaluation.kind = EvaluationOfExpr::Kind::Evaluated;
        evaluation.value = value;
        return evaluation;
    }

    const DeclBinding* binding = getBindingOfPath(value);
    switch (getLeafContent(binding)->contentClass)
    {
    // A reference to an enum case or to a generic value parameter stands for its value.
    //
    case DeclContentClass::EnumCase:
    case DeclContentClass::GenericValueParam:
        evaluation.kind = EvaluationOfExpr::Kind::Evaluated;
        evaluation.value = value;
        return evaluation;

    // The value of a link-time constant is known when the program is linked, and no
    // value stands for it before that yet.
    //
    case DeclContentClass::LinkTimeConstant:
        return getEvaluationOfUnsupportedExpr(
            expr,
            "the evaluation of an expression that names a link-time constant");

    case DeclContentClass::CompileTimeConstant:
        break;

    // We evaluate no reference to any other declaration yet.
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
        evaluation = evaluateExpr(context, initialValue, ioEvaluationsOfInitialValues);
        ioEvaluationsOfInitialValues.add(binding, evaluation);
    }
    if (evaluation.kind != EvaluationOfExpr::Kind::Evaluated)
        return evaluation;
    evaluation.value = substituteArgumentsOfPath(context, evaluation.value, value);
    if (isValueOfClass(evaluation.value, ValueClass::ErrorValue))
        evaluation.kind = EvaluationOfExpr::Kind::BlockedByError;
    return evaluation;
}

/// Evaluate `expr`, a `Call` whose type has no error, as a part of one evaluation, as
/// `evaluateExpr` does.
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
    KnownOperation operation = KnownOperation::None;
    if (isDeclarationOfCoreModule(function))
        operation = findKnownOperationOfFunction(function);
    if (operation == KnownOperation::None)
    {
        return getEvaluationOfUnsupportedExpr(
            expr,
            "the evaluation of a call of a function other than an arithmetic "
            "operator of the type `Int`");
    }

    List<const Value*> arguments;
    for (Index i = 1; i < expr->children.getCount(); i++)
    {
        const EvaluationOfExpr evaluationOfArgument =
            evaluateExpr(context, expr->children[i], ioEvaluationsOfInitialValues);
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
    evaluation.value = m_values.getCallValue(expr->type, callee, viewOfArguments);
    return evaluation;
}

bool Checker::isTermKnownAtLinkTime(const CheckContext& context, const PreparedTerm& term)
{
    switch (term.kind)
    {
    // A static value and a literal are known when the compiler runs, which is before
    // link time. A diagnostic has reported an error term, so we do not also find it to
    // be known too late.
    //
    case PreparedTerm::Kind::Error:
    case PreparedTerm::Kind::StaticValue:
    case PreparedTerm::Kind::Literal:
        return true;

    // The functions that an overload set names are known when the compiler runs. The
    // instance that the term gives a call of one of them is an expression of the
    // program.
    //
    case PreparedTerm::Kind::OverloadSet:
        if (!term.instance.expr)
            return true;
        return isExprKnownAtLinkTime(context, term.instance.expr);

    case PreparedTerm::Kind::Value:
    case PreparedTerm::Kind::Place:
        return isExprKnownAtLinkTime(context, term.expr);

    case PreparedTerm::Kind::Tuple:
        for (const PreparedTerm& element : term.elements)
        {
            if (!isTermKnownAtLinkTime(context, element))
                return false;
        }
        return true;

    // The result of a call is known when its arguments and its instance are.
    //
    case PreparedTerm::Kind::PendingCall:
        if (term.instance.expr && !isExprKnownAtLinkTime(context, term.instance.expr))
            return false;
        for (const PreparedTerm& argument : term.arguments)
        {
            if (!isTermKnownAtLinkTime(context, argument))
                return false;
        }
        return true;
    }
    SLANG_UNREACHABLE("a prepared term has no kind");
}

bool Checker::isExprKnownAtLinkTime(const CheckContext& context, const BodyNode* expr)
{
    // A diagnostic has reported an expression with an error, which rules nothing out.
    //
    if (expr->nodeClass == BodyNodeClass::ErrorExpr)
        return true;

    // A `ValueExpr` holds a constant or a reference to a declaration. A declaration
    // that is no variable is known when the compiler runs, as a function, an enum case
    // and a generic value parameter are. Of the variables, only a constant that a `let`
    // with the rate `Compile` or `Link` declares outside a function body is known at
    // link time. A variable that a statement declares is not: we infer no rate, and the
    // check of a statement does not read its modifiers yet.
    //
    if (expr->nodeClass == BodyNodeClass::ValueExpr)
    {
        if (!isValueOfClass(expr->value, ValueClass::Path))
            return true;
        const DeclContentClass contentClass =
            getLeafContent(getBindingOfPath(expr->value))->contentClass;
        switch (contentClass)
        {
        case DeclContentClass::CompileTimeConstant:
        case DeclContentClass::LinkTimeConstant:
            return true;
        case DeclContentClass::LocalBinding:
            return false;
        default:
            return !isSameOrContainedClass(contentClass, DeclContentClass::Var);
        }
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
        return isExprKnownAtLinkTime(context, initializer.node);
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
        if (!isExprKnownAtLinkTime(context, child))
            return false;
    }
    return true;
}

void Checker::reportGenericArgumentWithoutValue(
    const CheckContext& context,
    const DeclBinding* parameter,
    const PreparedTerm& argument,
    const JudgmentOfGenericArgument& judgment)
{
    const SourceRange range = getRangeOfNode(*context.tree, argument.syntax);
    switch (judgment.kind)
    {
    case JudgmentOfGenericArgument::Kind::HasValue:
        SLANG_UNREACHABLE("a report about a generic argument that has a value");

    case JudgmentOfGenericArgument::Kind::BlockedByError:
        return;

    case JudgmentOfGenericArgument::Kind::NotSupported:
        diagnoseNotSupportedYet(context, judgment.unsupportedConstruct, range);
        return;

    // The check of a term of which a type is expected reports what the term is instead,
    // with a report for each element of a tuple that is no type.
    //
    case JudgmentOfGenericArgument::Kind::DenotesNoType:
        checkPreparedTypeTerm(context, argument);
        return;

    // An argument that is no expression has a static value that is no value of the
    // program, or it is an overload set without a static value: several functions with
    // one name, among which only a call can choose.
    //
    case JudgmentOfGenericArgument::Kind::IsNoValue:
        {
            const Value* value = findStaticValueOfTerm(argument);
            if (!value)
            {
                reportTermThatIsOverloadSetOrExpression(context, argument);
                return;
            }
            StringBuilder whatWeGot;
            appendDescriptionOfValue(whatWeGot, value);
            diagnose(
                context,
                Diagnostics::ExpectedAValue{
                    .whatWeGot = whatWeGot.produceString(),
                    .location = range});
            return;
        }

    case JudgmentOfGenericArgument::Kind::HasAnotherType:
        {
            StringBuilder expectedText;
            appendValue(expectedText, getClassifierOfDeclaredParam(context, parameter));
            StringBuilder actualText;
            appendDefaultTypeOrDescriptionOfTerm(context, actualText, argument);
            diagnose(
                context,
                Diagnostics::TypeMismatch{
                    .expectedType = expectedText.produceString(),
                    .actualType = actualText.produceString(),
                    .expr = range});
            return;
        }

    case JudgmentOfGenericArgument::Kind::IsKnownTooLate:
        diagnose(context, Diagnostics::GenericArgumentNotKnownAtLinkTime{.expr = range});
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
    const List<PreparedGenericArgument>& arguments,
    const JudgmentOfGenericArguments& judgment)
{
    const Index index = judgment.indexOfFirstWithoutValue;
    SLANG_ASSERT(index != -1);
    reportGenericArgumentWithoutValue(
        context,
        getDeclaredParamsOfGeneric(generic->content)[index],
        arguments[index].term,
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
    const Value* elementType)
{
    // The type `T[N]` is the struct `Array` of the core module at the generic
    // arguments `T` and `N`, so the term must state exactly one element count. The
    // language also has the type `T[]`, of an array whose type does not state how
    // many elements it has, which we do not handle yet.
    //
    SLANG_ASSERT(!doesTypeHaveError(elementType));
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

    // The element count and the element type are two parts of the term, and a mistake
    // in each gets a report of its own, so we check both before we look at the result
    // of either.
    //
    auto positional = as<CSTPositionalArgument>(argumentNodes[0]);
    SLANG_ASSERT(positional);
    const Value* elementCount = checkElementCountTerm(context, positional->value);
    if (!checkThatElementTypeOfArrayTypeIsProper(context, term, elementType))
        return m_values.getErrorValue();
    if (isValueOfClass(elementCount, ValueClass::ErrorValue))
        return m_values.getErrorValue();
    return getArrayTypeAt(context, elementType, elementCount);
}

const Value* Checker::checkElementCountTerm(const CheckContext& context, const CSTTerm* term)
{
    // The element count is the generic argument of the value parameter of the struct
    // `Array`, so we judge it as we judge any generic argument.
    //
    const ConstArrayView<const DeclBinding*> parameters =
        getDeclaredParamsOfGeneric(getBindingOfPath(getArrayStruct())->content);
    SLANG_ASSERT(parameters.getCount() == 2);
    PreparedGenericArgument preparedCount;
    preparedCount.term = prepareTerm(context, term);
    const JudgmentOfGenericArgument judgmentOfCount =
        judgeGenericArgument(context, parameters[1], preparedCount);
    if (judgmentOfCount.kind != JudgmentOfGenericArgument::Kind::HasValue)
    {
        reportGenericArgumentWithoutValue(
            context,
            parameters[1],
            preparedCount.term,
            judgmentOfCount);
        return m_values.getErrorValue();
    }
    const SourceRange rangeOfElementCount = getRangeOfNode(*context.tree, term);
    if (!checkElementCountOfArrayType(context, judgmentOfCount.value, rangeOfElementCount))
        return m_values.getErrorValue();
    return judgmentOfCount.value;
}

bool Checker::checkElementCountOfArrayType(
    const CheckContext& context,
    const Value* elementCount,
    SourceRange range)
{
    // The language requires that an element count is not negative. We can tell only for
    // a constant: a count that mentions a generic value parameter, as `N - 1` does, is
    // negative for some generic arguments and not for others. A substitution can make
    // such a count a negative constant, and neither the checker nor the lowering tests
    // the count again then.
    //
    if (!isValueOfClass(elementCount, ValueClass::IntValue))
        return true;
    if (getIntegerOfIntValue(elementCount) >= 0)
        return true;
    diagnose(context, Diagnostics::InvalidArraySize{.location = range});
    return false;
}

bool Checker::checkThatElementTypeOfArrayTypeIsProper(
    const CheckContext& context,
    const CSTSubscriptTerm* term,
    const Value* elementType)
{
    // The type parameter of the struct `Array` takes a proper type, which is what a
    // generic argument that checks against its classifier denotes.
    //
    if (isProperType(elementType))
        return true;
    StringBuilder whatWeGot;
    appendDescriptionOfValue(whatWeGot, elementType);
    diagnose(
        context,
        Diagnostics::ExpectedAType{
            .whatWeGot = whatWeGot.produceString(),
            .expr = getRangeOfNode(*context.tree, term->base)});
    return false;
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
    // The struct `Vector` states no constraint, as the struct `Array` states none.
    //
    const Value* arguments[] = {
        elementType,
        m_values.getIntValue(getCoreType("Int"), int64_t(elementCount))};
    const SpecializationOfGeneric specialization = specializeGenericAtArguments(
        context,
        getCoreDeclaration("Vector"),
        makeConstArrayView(arguments, 2));
    SLANG_ASSERT(specialization.kind == SpecializationOfGeneric::Kind::Specialized);
    return specialization.reference;
}

bool Checker::isTypeOfCoreType(const Value* type, CoreType coreType)
{
    return SlangRemastered::isTypeOfCoreType(getBindingOfCoreModule(), type, coreType);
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
    if (getContentOfPath(path)->contentClass == DeclContentClass::TypeAlias)
        return getTypeOfReference(context, path);
    return path;
}

} // namespace SlangRemastered
