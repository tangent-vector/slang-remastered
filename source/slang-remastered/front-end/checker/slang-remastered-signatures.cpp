// slang-remastered-signatures.cpp
#include "slang-remastered/front-end/checker/slang-remastered-checker-internal.h"

//
// # The Analysis `Signature`
//
// This file implements the analysis that computes the type which a declaration states
// for what it declares. What the type is depends on the kind of the declaration:
//
// - For a variable or a property, it is the type that the declaration writes after its
//   name.
// - For a function, an entry point or a constructor, it is a function type, which we
//   build from the type of each parameter and from the result type.
// - For a type alias, it is the type that the alias names.
// - For an enum case, it is the type of the `enum` declaration that holds the case.
// - For a subscript, it is the type of the elements, which the declaration writes as
//   its result type.
//
// In each case the analysis checks the type terms of the declaration, and the names in
// those terms are looked up from the scope around the declaration, so that a generic
// parameter of the declaration is found and a parameter of a function is not.
//

namespace SlangRemastered
{

namespace
{

/// Get the scope from which the names in the signature of the declaration of `binding`
/// are looked up.
///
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

    return binding->scope;
}

/// Get the function signature of `declaration`, which must be the node of a function,
/// of an entry point, of a constructor or of a subscript.
///
const CSTFunctionSignature* getSignatureOfCallable(const CSTNode* declaration)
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

/// Get the type term of `clause`, or null when the source text lacks the clause or its
/// type. `clause` is null for a declaration that has no such clause.
///
/// The parser has reported a clause that lacks its type.
///
const CSTTerm* getTypeTermOrNull(const CSTTypeAscriptionClause* clause)
{
    if (!clause)
        return nullptr;
    return clause->type;
}

} // namespace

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

PassingMode getPassingModeOfParameter(const DeclBinding* binding)
{
    auto parameter = as<CSTParameterDeclaration>(binding->syntaxNode);
    SLANG_ASSERT(parameter);

    // A parameter whose type the source text lacks has no type term, and one that
    // states no passing mode has a type term of another class. Both have the mode that
    // the language gives a parameter by default.
    //
    const CSTTerm* typeTerm = getTypeTermOrNull(parameter->typeAscription);
    if (!typeTerm)
        return PassingMode::In;
    auto passingModeTerm = as<CSTPassingModeTerm>(typeTerm);
    if (!passingModeTerm)
        return PassingMode::In;
    return getPassingModeOfTerm(*binding->tree, passingModeTerm);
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
            result.value = checkOptionalTypeTerm(context, alias->type);
            return result;
        }

    case DeclContentClass::EnumCase:
        result.value = getTypeOfEnumCase(context, binding);
        return result;

    case DeclContentClass::Property:
        {
            auto property = as<CSTPropertyDeclaration>(binding->syntaxNode);
            SLANG_ASSERT(property);
            result.value =
                checkOptionalTypeTerm(context, getTypeTermOrNull(property->typeAscription));
            return result;
        }

    // Validation reports a subscript that has no result type.
    //
    case DeclContentClass::Subscript:
        {
            const CSTFunctionSignature* signature = getSignatureOfCallable(binding->syntaxNode);
            const CSTTerm* elementType = nullptr;
            if (signature && signature->resultType)
                elementType = signature->resultType->type;
            result.value = checkOptionalTypeTerm(context, elementType);
            return result;
        }

    default:
        break;
    }
    SLANG_UNREACHABLE(
        "the schema gives the analysis `Signature` to a class that it does not handle");
}

/// Check `term` as a type term, when the source text has it.
///
/// `term` is null for a type term that the source text lacks, and the result is then
/// the error value. The caller's comments say what has reported the lack.
///
const Value* Checker::checkOptionalTypeTerm(const CheckContext& context, const CSTTerm* term)
{
    if (!term)
        return m_values.getErrorValue();
    return checkTypeTerm(context, term);
}

/// Get the type of the variable of `binding`.
///
const Value* Checker::getTypeOfVariable(const CheckContext& context, const DeclBinding* binding)
{
    // A variable declaration has one of three forms. Each form can state a type, and
    // the two forms outside a parameter list can state an initial value.
    //
    const CSTTypeAscriptionClause* typeAscription = nullptr;
    bool hasInitialValue = false;
    bool isParameter = false;
    if (auto variable = as<CSTVariableDeclaration>(binding->syntaxNode))
    {
        typeAscription = variable->typeAscription;
        hasInitialValue = variable->initialValue != nullptr;
    }
    else if (auto programParameter = as<CSTProgramParameterDeclaration>(binding->syntaxNode))
    {
        typeAscription = programParameter->typeAscription;
        hasInitialValue = programParameter->initialValue != nullptr;
    }
    else
    {
        auto parameter = as<CSTParameterDeclaration>(binding->syntaxNode);
        SLANG_ASSERT(parameter);
        typeAscription = parameter->typeAscription;
        isParameter = true;
    }

    if (typeAscription)
    {
        // A parameter states its passing mode before its type, and the mode is not
        // part of the type of the variable. `getPassingModeOfParameter` reads it.
        //
        const CSTTerm* typeTerm = typeAscription->type;
        if (isParameter && typeTerm)
        {
            if (auto passingModeTerm = as<CSTPassingModeTerm>(typeTerm))
                typeTerm = passingModeTerm->type;
        }

        // The parser has reported a type ascription that lacks its type.
        //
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
    // initial value of such a variable, and the type of the result is the type of the
    // variable.
    //
    if (hasInitialValue)
    {
        const BodyNode* initialValue = require(context.run, Analysis::Initializer, binding).node;
        if (!initialValue)
            return m_values.getErrorValue();
        return initialValue->type;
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

    // The parameter scope of a callable holds the bindings of its parameters, in their
    // order. The type of a parameter is a fact of its own, because the body of the
    // callable needs the type of one parameter without the others.
    //
    List<FuncTypeParamDesc> params;
    for (const DeclBinding* parameter : content->parameterScope->bindings)
    {
        SLANG_ASSERT(getLeafContent(parameter)->contentClass == DeclContentClass::Param);
        FuncTypeParamDesc param;
        param.passingMode = getPassingModeOfParameter(parameter);
        param.type = require(context.run, Analysis::Signature, parameter).value;
        params.add(param);
    }

    // The signature node is null only for a declaration that the source text lacks,
    // which has no parameters, no result type and no effects.
    //
    const CSTFunctionSignature* signature = getSignatureOfCallable(binding->syntaxNode);

    // A constructor returns a value of the type that it is a member of, and validation
    // reports one that states a result type. Any other callable returns a value of the
    // result type that it states, and nothing when it states none.
    //
    const Value* resultType = m_values.getUnitType();
    if (content->contentClass == DeclContentClass::Constructor)
        resultType = getResultTypeOfConstructor(context, binding);
    else if (signature && signature->resultType)
        resultType = checkOptionalTypeTerm(context, signature->resultType->type);

    // A callable states the type of the errors that it throws in a `throws` clause.
    // The grammar allows several effect clauses, and validation reports each clause
    // that a declaration cannot have, so we read the first `throws` clause.
    //
    const Value* errorType = nullptr;
    if (signature)
    {
        for (Index i = 0; i < signature->effects.getCount() && !errorType; i++)
        {
            if (auto throwsClause = as<CSTThrowsClause>(signature->effects[i]))
                errorType = checkOptionalTypeTerm(context, throwsClause->errorType);
        }
    }

    return m_values.getFuncType(
        makeConstArrayView(params.getBuffer(), params.getCount()),
        resultType,
        errorType);
}

/// Get the type of the values that the constructor of `binding` returns.
///
const Value* Checker::getResultTypeOfConstructor(
    const CheckContext& context,
    const DeclBinding* binding)
{
    // The binding of a constructor has a scope, because only the binding of a module
    // has none.
    //
    const DeclContent* owner = binding->scope->owner;
    switch (owner->contentClass)
    {
    case DeclContentClass::Struct:
        return getReferenceFromInside(context, owner->binding, getRangeToReport(binding));

    // The type that a constructor of an extension returns is the type that the
    // extension extends, and the type that a constructor of an interface returns is the
    // type that conforms to the interface. We compute neither yet.
    //
    case DeclContentClass::Interface:
    case DeclContentClass::Extension:
        diagnoseNotSupportedYet(
            context,
            "a constructor of an interface or of an extension",
            getRangeToReport(binding));
        return m_values.getErrorValue();

    // Validation reports a constructor that stands anywhere else.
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
    return getReferenceFromInside(context, owner->binding, getRangeToReport(binding));
}

} // namespace SlangRemastered
