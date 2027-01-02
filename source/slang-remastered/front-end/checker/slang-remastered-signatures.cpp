// slang-remastered-signatures.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"

//
// # The Analysis `Signature`
//
// This file implements the analysis that computes the type of what a declaration
// declares, the proposition of a witness parameter, and the proposition of a
// conformance requirement. What the fact is depends on the kind of the declaration:
//
// - For a variable, it is the type that the declaration writes after its name, or the
//   type of its initial value when the declaration writes none.
// - For a property, it is the type that the declaration writes after its name.
// - For a function, an entry point or a constructor, it is a function type, which we
//   build from the type of each parameter and from the result type. A function that
//   is called on an instance has the type of the instance as the type of a first
//   parameter, which its declaration does not state.
// - For a type alias, it is the type that the alias names.
// - For an enum case, it is the type of the `enum` declaration that holds the case.
// - For a subscript, it is the type of the elements, which the declaration writes as
//   its result type.
// - For a generic value parameter, it is the type that the parameter writes after its
//   name, which is the type of each of its generic arguments.
// - For a witness parameter, it is no type: it is the proposition that a witness for
//   the parameter proves, which `slang-remastered-conformances.cpp` computes. The
//   constraint that a type parameter states after its name, or a `where` clause,
//   states the proposition of its witness parameter, and no term states the
//   proposition of the self witness parameter of an interface.
// - For a conformance requirement, it is no type either: it is the proposition that
//   its base states, which that file computes as well.
//
// The analysis checks the type terms that the declaration states, and the names in
// those terms are looked up from the scope around the declaration, so that a generic
// parameter of the declaration is found and a parameter of a function is not. The
// term of a base of an interface is the one exception: its conformance requirement
// stands in the member scope of the interface, and the names of the term are looked
// up from the scope around that member scope, because the bases clause stands before
// the body of the interface. `getScopeOfSignature` gives the scope for each kind of
// declaration.
//

namespace SlangRemastered
{

const Scope* getScopeOfSignature(const DeclBinding* binding)
{
    // The generic parameters of a declaration are in scope in its signature, and the
    // scope that holds them has the scope of the declaration as its parent.
    //
    if (binding->content->contentClass == DeclContentClass::Generic)
        return binding->content->parameterScope;

    // The scope of a parameter is the parameter scope of its callable, which holds
    // the other parameters. The type of a parameter cannot refer to them, so the lookup
    // starts in the scope around the parameter scope.
    //
    if (getLeafContent(binding)->contentClass == DeclContentClass::Param)
        return binding->scope->parent;

    // The bases clause of an interface stands before the body of the interface, so
    // the names of a base are looked up from the scope around the members, as those
    // of a base of a nominal type are. That scope holds the generic parameters of the
    // interface when it has any.
    //
    if (binding->content->contentClass == DeclContentClass::ConformanceRequirement)
    {
        if (isConformanceRequirementOfBaseOfInterface(binding))
            return binding->scope->parent;
    }

    return binding->scope;
}

const CSTFunctionSignature* getSignatureOfDeclaration(const CSTNode* declaration)
{
    if (auto function = as<CSTFunctionDeclaration>(declaration))
        return function->signature;
    if (auto entryPoint = as<CSTEntryPointDeclaration>(declaration))
        return entryPoint->signature;
    if (auto constructor = as<CSTConstructorDeclaration>(declaration))
        return constructor->signature;
    auto subscript = as<CSTSubscriptDeclaration>(declaration);
    SLANG_ASSERT(subscript);
    return subscript->signature;
}

const CSTTerm* getTypeTermOrNull(const CSTTypeAscriptionClause* clause)
{
    if (!clause)
        return nullptr;
    return clause->type;
}

namespace
{

/// Get the passing mode that the keyword of `term` states.
///
PassingMode getPassingModeOfTerm(const SyntaxTree& tree, const CSTPassingModeTerm* term)
{
    static const PassingMode kPassingModes[] = {
        PassingMode::In,
        PassingMode::Out,
        PassingMode::InOut,
        PassingMode::Ref,
        PassingMode::Borrow,
    };
    const UnownedStringSlice keyword = getSpellingOrEmpty(tree, term->passingMode);
    for (const PassingMode passingMode : kPassingModes)
    {
        if (keyword == UnownedStringSlice(getKeywordOfPassingMode(passingMode)))
            return passingMode;
    }

    // The parser creates a term with a passing mode only when it has read one of the
    // five keywords.
    //
    SLANG_UNREACHABLE("a term with a passing mode has no keyword of a passing mode");
}

} // namespace

const CSTTerm* takePassingModeOffTerm(
    const SyntaxTree& tree,
    const CSTTerm* term,
    PassingMode& outPassingMode)
{
    outPassingMode = PassingMode::In;
    auto passingModeTerm = as<CSTPassingModeTerm>(term);
    if (!passingModeTerm)
        return term;
    outPassingMode = getPassingModeOfTerm(tree, passingModeTerm);
    return passingModeTerm->type;
}

const CSTThrowsClause* findThrowsClause(const CSTList<CSTEffectClause>& effects)
{
    for (Index i = 0; i < effects.getCount(); i++)
    {
        if (auto throwsClause = as<CSTThrowsClause>(effects[i]))
            return throwsClause;
    }
    return nullptr;
}

PassingMode getPassingModeOfParameter(const DeclBinding* binding)
{
    auto parameter = as<CSTParameterDeclaration>(binding->syntaxNode);
    SLANG_ASSERT(parameter);

    // A parameter whose type ascription the source text lacks has no type term, and
    // has the mode that the language gives a parameter by default.
    //
    PassingMode passingMode = PassingMode::In;
    if (const CSTTerm* typeTerm = getTypeTermOrNull(parameter->typeAscription))
        takePassingModeOffTerm(*binding->tree, typeTerm, passingMode);
    return passingMode;
}

AnalysisResult Checker::computeSignature(AnalysisRun& run)
{
    SLANG_ASSERT(run.key.analysis == Analysis::Signature);
    const DeclBinding* binding = run.key.binding;
    const DeclContent* content = getLeafContent(binding);

    CheckContext context;
    context.run = &run;
    context.scope = getScopeOfSignature(binding);
    context.tree = binding->tree;

    AnalysisResult result;
    if (isSameOrContainedClass(content->contentClass, DeclContentClass::Var))
    {
        result.value = getTypeOfVariable(context, binding);
        return result;
    }
    switch (content->contentClass)
    {
    case DeclContentClass::Func:
    case DeclContentClass::EntryPoint:
    case DeclContentClass::Constructor:
        result.value = getFuncTypeOfCallable(context, content);
        return result;

    case DeclContentClass::TypeAlias:
        {
            auto alias = as<CSTTypeAliasDeclaration>(binding->syntaxNode);
            SLANG_ASSERT(alias);
            result.value = checkAndGetValueOfProperTypeTerm(context, alias->type);
            return result;
        }

    case DeclContentClass::EnumCase:
        result.value = getTypeOfEnumCase(context, binding);
        return result;

    case DeclContentClass::WitnessParam:
        result.value = getPropositionOfWitnessParam(context, binding);
        return result;

    case DeclContentClass::GenericValueParam:
        result.value = getTypeOfGenericValueParam(context, binding);
        return result;

    case DeclContentClass::ConformanceRequirement:
        result.value = getPropositionOfConformanceRequirement(context, binding);
        return result;

    case DeclContentClass::Property:
        {
            auto property = as<CSTPropertyDeclaration>(binding->syntaxNode);
            SLANG_ASSERT(property);
            result.value =
                checkOptionalTypeTerm(context, getTypeTermOrNull(property->typeAscription));
            return result;
        }

    // A subscript states the type of its elements as its result type, and validation
    // reports a subscript that states none.
    //
    case DeclContentClass::Subscript:
        {
            const CSTFunctionSignature* signature = getSignatureOfDeclaration(binding->syntaxNode);
            result.value = m_values.getErrorValue();
            if (signature->resultType)
                result.value =
                    checkAndGetValueOfProperTypeTerm(context, signature->resultType->type);
            return result;
        }

    default:
        break;
    }
    SLANG_UNREACHABLE(
        "the schema gives the analysis `Signature` to a class that it does not handle");
}

/// Check `term` as a type term, when there is one.
///
/// `term` is the result of `getTypeTermOrNull` for the type ascription of a
/// declaration. It is null when the declaration must have a type ascription and the
/// source text lacks it, which the parser has reported, and the result is then the
/// error value, without another report.
///
ValueRef<ProperType> Checker::checkOptionalTypeTerm(
    const CheckContext& context,
    const CSTTerm* term)
{
    // The error value stands in for the type that a missing term was meant to state.
    //
    if (!term)
        return cast<ProperType>(m_values.getErrorValue());
    return checkAndGetValueOfProperTypeTerm(context, term);
}

bool doesPathStateGenericArguments(const Value* path)
{
    for (const Value* part = path; part; part = getBaseOfPath(part))
    {
        if (isValueOfClass(part, ValueClass::SpecializedValue))
            return true;
    }
    return false;
}

/// Get the type of the generic value parameter of `binding`: the type that the
/// parameter states after its name, which is the classifier of the parameter.
///
/// Returns the error value for a parameter whose type is neither `Int` nor an enum
/// type, and for an enum type whose declaration is generic or stands inside a generic
/// declaration. The function reports such a type, unless the type is the error value
/// itself, which the check of the type term has reported or the parser has.
///
const Value* Checker::getTypeOfGenericValueParam(
    const CheckContext& context,
    const DeclBinding* binding)
{
    auto parameter = as<CSTGenericValueParameter>(binding->syntaxNode);
    SLANG_ASSERT(parameter);
    const Value* type =
        checkOptionalTypeTerm(context, getTypeTermOrNull(parameter->typeAscription));
    if (isErrorValue(type))
        return type;

    // The language allows a value of an integer type or of an enum type as the generic
    // argument of a value parameter. Of the integer types of the core module, we handle
    // `Int` alone yet, and we report each other one as not supported. A parameter of
    // any other type that is no enum type is a mistake in the program.
    //
    if (type == getCoreType(CoreType::Int))
        return type;
    if (isIntegerType(type))
    {
        diagnoseNotSupportedYet(
            context,
            "a generic value parameter of an integer type other than 'Int'",
            getRangeToReport(binding));
        return m_values.getErrorValue();
    }
    if (!isEnumType(type))
    {
        StringBuilder textOfType;
        appendValue(textOfType, type);
        diagnose(
            context,
            Diagnostics::GenericValueParameterTypeNotSupported{
                .type = textOfType.produceString(),
                .decl = getRangeToReport(binding)});
        return m_values.getErrorValue();
    }

    // The type of an enum whose declaration is generic, or stands inside a generic
    // declaration, is a path that states generic arguments. Those can name a generic
    // parameter that stands before the value parameter in the declaration of both, as
    // `E<T>` does in `struct S<T, let e : E<T>>`. The classifier of the parameter is
    // then that type at the generic arguments before the argument of the parameter,
    // which the check of a generic argument does not compute yet. We do not tell apart
    // a type whose generic arguments name no generic parameter, as `E<Int>` does, and
    // report it as well.
    //
    if (doesPathStateGenericArguments(type))
    {
        diagnoseNotSupportedYet(
            context,
            "a generic value parameter whose type is an enum that is generic or that a "
            "generic declaration holds",
            getRangeToReport(binding));
        return m_values.getErrorValue();
    }
    return type;
}

/// Get the type of the variable of `binding`.
///
const Value* Checker::getTypeOfVariable(const CheckContext& context, const DeclBinding* binding)
{
    const CSTNode* declaration = binding->syntaxNode;
    const bool isParameter = getLeafContent(binding)->contentClass == DeclContentClass::Param;
    if (const CSTTypeAscriptionClause* typeAscription = getTypeAscriptionOfVariable(declaration))
    {
        // A parameter states its passing mode before its type, and the mode is not
        // part of the type of the variable. `getPassingModeOfParameter` reads it.
        //
        const CSTTerm* typeTerm = getTypeTermOrNull(typeAscription);
        if (typeTerm)
        {
            if (isParameter)
            {
                PassingMode passingMode;
                typeTerm = takePassingModeOffTerm(*context.tree, typeTerm, passingMode);
            }
        }
        return checkOptionalTypeTerm(context, typeTerm);
    }

    // A parameter always has a type ascription in a syntax tree, so the variable is a
    // declaration that may leave its type out. A field is the one such variable that
    // must state its type, and validation reports a field that states none.
    //
    SLANG_ASSERT(!isParameter);
    if (getLeafContent(binding)->contentClass == DeclContentClass::Field)
        return m_values.getErrorValue();

    // Any other variable takes its type from its initial value when it states none, and
    // we report a variable that has neither. The analysis `Initializer` settles the
    // initial value of such a variable, and the type of the settled expression is the
    // type of the variable.
    //
    if (getInitialValueOfVariable(declaration))
    {
        // The fact has no node when the initial value depends on itself, which
        // `requireFact` has reported.
        //
        const BodyNode* initialValue =
            requireFact(context.run, Analysis::Initializer, binding).node;
        if (!initialValue)
            return m_values.getErrorValue();
        return initialValue->classifier;
    }
    diagnose(
        context,
        Diagnostics::VariableNeedsTypeOrInitialValue{.name = getRangeToReport(binding)});
    return m_values.getErrorValue();
}

/// Get the function type of the callable with the leaf content `content`: a function,
/// an entry point or a constructor.
///
const Value* Checker::getFuncTypeOfCallable(const CheckContext& context, const DeclContent* content)
{
    const DeclBinding* binding = content->binding;

    // A function that is called on an instance takes the instance as its first
    // parameter. The passing mode of that parameter lets the function read the
    // instance, or change it where it is when the function states `[mutating]`.
    //
    List<FuncTypeParamDesc> params;
    if (getInstanceSourceOfCallable(binding) == InstanceSource::Receiver)
    {
        FuncTypeParamDesc instanceParam;
        instanceParam.passingMode = getPassingModeOfInstanceOfFunction(binding);
        instanceParam.type = getTypeOfInstancesThatMemberWorksOn(context, binding);
        params.add(instanceParam);
    }

    // The parameter scope of a callable holds the bindings of its parameters, in their
    // order. The type of a parameter is a fact of its own, because the body of the
    // callable needs the type of one parameter without the others.
    //
    for (const DeclBinding* parameter : content->parameterScope->bindings)
    {
        SLANG_ASSERT(getLeafContent(parameter)->contentClass == DeclContentClass::Param);
        FuncTypeParamDesc param;
        param.passingMode = getPassingModeOfParameter(parameter);
        param.type = requireFact(context.run, Analysis::Signature, parameter).value;
        params.add(param);
    }

    // A constructor returns a value of the type that it is a member of, and validation
    // reports one that states a result type. Any other callable returns a value of the
    // result type that it states, and nothing when it states none.
    //
    const CSTFunctionSignature* signature = getSignatureOfDeclaration(binding->syntaxNode);
    const Value* resultType = m_values.getUnitType();
    if (content->contentClass == DeclContentClass::Constructor)
        resultType = getTypeOfInstancesThatMemberWorksOn(context, binding);
    else if (signature->resultType)
    {
        resultType = checkAndGetValueOfProperTypeTerm(context, signature->resultType->type);
    }

    // A callable states the type of the errors that it throws in a `throws` clause.
    //
    ValueRef<ProperType> errorType;
    if (const CSTThrowsClause* throwsClause = findThrowsClause(signature->effects))
        errorType = checkAndGetValueOfProperTypeTerm(context, throwsClause->errorType);

    return m_values.getFuncType(
        makeConstArrayView(params.getBuffer(), params.getCount()),
        resultType,
        errorType);
}

/// Get the type of the instances that the member of `binding` works on: the type of
/// the instance that a function is called on, or of the instance that a constructor
/// returns.
///
/// `binding` must be the binding of a function that is called on an instance, or of a
/// constructor.
///
/// Returns the error value in three cases:
///
/// - The member is a constructor of an interface. The function reports the member as
///   not supported.
/// - The member is a member of an extension whose extended type a diagnostic has
///   reported.
/// - The member is a member of a declaration that is neither a nominal type
///   declaration, nor an interface, nor an extension, which validation has reported.
///
const Value* Checker::getTypeOfInstancesThatMemberWorksOn(
    const CheckContext& context,
    const DeclBinding* binding)
{
    SLANG_ASSERT(getInstanceSourceOfCallable(binding) != InstanceSource::None);

    // The binding of a member has a scope, because only the binding of a module has
    // none.
    //
    const DeclContent* owner = binding->scope->owner;

    // A member of a nominal type declaration works on an instance of the type that
    // the declaration declares, as the code of the declaration sees that type.
    //
    if (isSameOrContainedClass(owner->contentClass, DeclContentClass::NominalType))
        return getSelfReference(context, owner->binding);
    switch (owner->contentClass)
    {
    // A function of an interface works on an instance of the conforming type of the
    // interface. We do not support a constructor of an interface yet: it would be a
    // requirement that an instance of a conforming type can be created from arguments
    // for the parameters of the constructor.
    //
    case DeclContentClass::Interface:
        if (getInstanceSourceOfCallable(binding) == InstanceSource::Result)
        {
            diagnoseNotSupportedYet(
                context,
                "a constructor of an interface",
                getRangeToReport(binding));
            return m_values.getErrorValue();
        }
        return getReferenceFromInside(context, getConformingTypeParamOfInterface(owner));

    // A member of an extension works on an instance of the type that the extension
    // extends.
    //
    case DeclContentClass::Extension:
        return requireFact(context.run, Analysis::ExtendedType, owner->binding).value;

    // Validation reports a function that is called on an instance, or a constructor,
    // that stands anywhere else.
    //
    default:
        return m_values.getErrorValue();
    }
}

/// Get the type of the enum case of `binding`.
///
const Value* Checker::getTypeOfEnumCase(const CheckContext& context, const DeclBinding* binding)
{
    // A case is a value of the `enum` declaration that holds it. Validation reports a
    // case that stands anywhere else.
    //
    const DeclContent* owner = binding->scope->owner;
    if (owner->contentClass != DeclContentClass::Enum)
        return m_values.getErrorValue();
    return getSelfReference(context, owner->binding);
}

} // namespace SlangRemastered
