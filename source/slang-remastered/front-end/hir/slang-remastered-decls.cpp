// slang-remastered-decls.cpp
#include "slang-remastered/front-end/hir/slang-remastered-decls.h"

#include "slang-remastered/front-end/hir/slang-remastered-class-hierarchy.h"

//
// This file holds the tables behind `getDeclContentClassInfo`, `getNameOfAnalysis` and
// `findRateInfo`. Text templates generate them from the schema
// `slang-remastered-decl-defs.lua`, so that a class, an analysis or a rate that a change
// adds to the schema has its entry without a change to this file. `../front-end.md`
// describes text templates.
//
// The file also holds the functions that answer a question about a scope or a
// binding: the search for the bindings of a scope with one name, the leaf content of
// a binding, whether a declaration is overloadable, how a callable gets an instance
// to work on, and the range at which a diagnostic reports a declaration.
//

namespace SlangRemastered
{

namespace
{

// clang-format off
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/hir/slang-remastered-decl-defs.lua")
%
% -- The C++ expression for a description of a class, which is null when the class has
% -- none.
% local function getStringOrNull(text)
%     return text and ('"' .. text .. '"') or "nullptr"
% end
%
% -- The C++ expression for the content class with the name `className`, which is
% -- `Count` when a rate gives a keyword no class.
% local function getClassOrCount(className)
%     return "DeclContentClass::" .. (className or "Count")
% end
%
% -- The C++ expression for the bit set of the analyses of `class`.
% local function getAnalysisBits(class)
%     local bits = "0"
%     for _, analysis in ipairs(schema.analyses) do
%         if class.analyses[analysis.name] then
%             bits = bits .. " | (1u << uint32_t(Analysis::" .. analysis.name .. "))"
%         end
%     end
%     return bits
% end
%
% -- The initializer of the `RateInfo` of `rate`, which has no name when `rate` is the
% -- record of the declarations without a rate modifier.
% local function getRateInitializer(rate)
%     return "{.name = " .. getStringOrNull(rate.name)
%         .. ", .classOfLet = " .. getClassOrCount(rate.classOfLet)
%         .. ", .classOfVar = " .. getClassOrCount(rate.classOfVar)
%         .. ", .classOfParam = " .. getClassOrCount(rate.classOfParam)
%         .. ", .isRateOfEntryPointParameter = "
%         .. (rate.isRateOfEntryPointParameter and "true" or "false") .. "}"
% end

/// The `DeclContentClassInfo` of each class, at the index that is the value of the class.
///
const DeclContentClassInfo kContentClassInfos[] = {
% for _, class in ipairs(schema.classes) do
    {
        .name = "$(class.name)",
        .description = $(getStringOrNull(class.description)),
        .descriptionAsContainer = $(getStringOrNull(class.descriptionAsContainer)),
        .isAbstract = $(class.isAbstract and "true" or "false"),
        .containedClassCount = $(class.containedClassCount),
        .hasParameterScope = $(class.hasParameterScope and "true" or "false"),
        .hasMemberScope = $(class.hasMemberScope and "true" or "false"),
        .hasNamedMembers = $(class.hasNamedMembers and "true" or "false"),
        .isOverloadable = $(class.isOverloadable and "true" or "false"),
        .denotesType = $(class.denotesType and "true" or "false"),
        .analyses = $(getAnalysisBits(class)),
    },
% end
};

/// The name of each analysis, at the index that is the value of the analysis.
///
const char* const kAnalysisNames[] = {
% for _, analysis in ipairs(schema.analyses) do
    "$(analysis.name)",
% end
};

/// The `RateInfo` of each rate, in the order of the schema.
///
const RateInfo kRateInfos[] = {
% for _, rate in ipairs(schema.rates) do
    $(getRateInitializer(rate)),
% end
};

/// The `RateInfo` of the declarations that have no rate modifier.
///
const RateInfo kInfoOfDeclarationsWithoutRate = $(getRateInitializer(schema.withoutRate));
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/hir/slang-remastered-decls.cpp.fiddle"
#endif // FIDDLE END
// clang-format on

static_assert(SLANG_COUNT_OF(kContentClassInfos) == size_t(DeclContentClass::Count));
static_assert(SLANG_COUNT_OF(kAnalysisNames) == size_t(Analysis::Count));

/// Does the declaration of `binding`, a function or an interface, state an attribute
/// whose name is the single part `name`?
///
bool doesDeclarationStateAttributeWithName(const DeclBinding* binding, const char* name)
{
    // The node of a function or of an interface is its declaration, which holds its
    // attributes among its modifiers.
    //
    auto declaration = as<CSTDeclaration>(binding->syntaxNode);
    SLANG_ASSERT(declaration);
    const CSTList<CSTModifier> modifiers = declaration->modifiers;
    for (Index i = 0; i < modifiers.getCount(); i++)
    {
        if (asAttributeWithName(*binding->tree, modifiers[i], name))
            return true;
    }
    return false;
}

} // namespace

const DeclContentClassInfo& getDeclContentClassInfo(DeclContentClass contentClass)
{
    SLANG_ASSERT(contentClass < DeclContentClass::Count);
    return kContentClassInfos[Index(contentClass)];
}

bool isSameOrContainedClass(DeclContentClass contentClass, DeclContentClass outerClass)
{
    return isIndexOfSameOrContainedClass(
        Index(contentClass),
        Index(outerClass),
        getDeclContentClassInfo(outerClass).containedClassCount);
}

const char* getNameOfAnalysis(Analysis analysis)
{
    SLANG_ASSERT(analysis < Analysis::Count);
    return kAnalysisNames[Index(analysis)];
}

bool doesContentClassHaveAnalysis(DeclContentClass contentClass, Analysis analysis)
{
    SLANG_ASSERT(analysis < Analysis::Count);
    return (getDeclContentClassInfo(contentClass).analyses & (1u << uint32_t(analysis))) != 0;
}

const RateInfo* findRateInfo(UnownedStringSlice name)
{
    for (const RateInfo& rateInfo : kRateInfos)
    {
        if (name == UnownedStringSlice(rateInfo.name))
            return &rateInfo;
    }
    return nullptr;
}

const RateInfo& getInfoOfDeclarationsWithoutRate()
{
    return kInfoOfDeclarationsWithoutRate;
}

ConstArrayView<const DeclBinding*> findBindingsWithName(const Scope& scope, UnownedStringSlice name)
{
    // The bindings are in the order of their names, so the bindings with one name are
    // consecutive. A binary search finds the first binding whose name is not less than
    // `name`, and the bindings with the name run from there.
    //
    const ConstArrayView<const DeclBinding*> bindingsByName = scope.bindingsByName;
    Index first = 0;
    Index end = bindingsByName.getCount();
    while (first < end)
    {
        const Index middle = first + (end - first) / 2;
        if (compare(bindingsByName[middle]->name, name) < 0)
            first = middle + 1;
        else
            end = middle;
    }
    Index count = 0;
    while (first + count < bindingsByName.getCount() && bindingsByName[first + count]->name == name)
        count++;
    return makeConstArrayView(bindingsByName.getBuffer() + first, count);
}

const DeclContent* getLeafContent(const DeclBinding* binding)
{
    // A declaration has at most one generic parameters clause, so a generic content
    // wraps a content of another class.
    //
    const DeclContent* content = binding->content;
    if (content->contentClass != DeclContentClass::Generic)
        return content;
    SLANG_ASSERT(content->innerContent->contentClass != DeclContentClass::Generic);
    return content->innerContent;
}

const DeclBinding* getConformingTypeParamOfInterface(const DeclContent* interfaceContent)
{
    // The parameter scope of the content of an interface holds two bindings: the
    // conforming type, and then the self witness parameter. The generic parameters of a generic
    // interface are in the parameter scope of the generic content around it.
    //
    SLANG_ASSERT(interfaceContent->contentClass == DeclContentClass::Interface);
    const ConstArrayView<const DeclBinding*> parameters =
        interfaceContent->parameterScope->bindings;
    SLANG_ASSERT(parameters.getCount() == 2);
    SLANG_ASSERT(parameters[0]->content->contentClass == DeclContentClass::ConformingTypeParam);
    return parameters[0];
}

const DeclBinding* getSelfWitnessParamOfInterface(const DeclContent* interfaceContent)
{
    SLANG_ASSERT(interfaceContent->contentClass == DeclContentClass::Interface);
    const ConstArrayView<const DeclBinding*> parameters =
        interfaceContent->parameterScope->bindings;
    SLANG_ASSERT(parameters.getCount() == 2);
    SLANG_ASSERT(parameters[1]->content->contentClass == DeclContentClass::WitnessParam);
    return parameters[1];
}

ConstArrayView<const DeclBinding*> getDeclaredParamsOfGeneric(const DeclContent* genericContent)
{
    // Collection adds the witness parameters of a generic content after the
    // parameters that the clause declares.
    //
    SLANG_ASSERT(genericContent->contentClass == DeclContentClass::Generic);
    const ConstArrayView<const DeclBinding*> parameters = genericContent->parameterScope->bindings;
    Index declaredCount = 0;
    while (declaredCount < parameters.getCount())
    {
        const DeclContentClass contentClass = parameters[declaredCount]->content->contentClass;
        if (contentClass == DeclContentClass::WitnessParam)
            break;
        declaredCount++;
    }
    return parameters.head(declaredCount);
}

bool isSelfWitnessParam(const DeclBinding* binding)
{
    // The witness parameter of a constraint stands in the parameter scope of a
    // generic content, and the self witness parameter in that of an interface.
    //
    if (binding->content->contentClass != DeclContentClass::WitnessParam)
        return false;
    return binding->scope->owner->contentClass == DeclContentClass::Interface;
}

bool isWitnessParamOfWhereClause(const DeclBinding* binding)
{
    // The node of the witness parameter of a constraint is the clause that states
    // the constraint.
    //
    if (binding->content->contentClass != DeclContentClass::WitnessParam)
        return false;
    return is<CSTWhereClause>(binding->syntaxNode);
}

OperatorFixity getFixityOfFunction(const DeclBinding* function)
{
    // The node of a function is its declaration, which holds the fixity modifier among
    // its modifiers. Two fixity modifiers exclude each other, and the validation of
    // declarations has reported the later of two, so the first fixity modifier is the
    // one to read.
    //
    auto declaration = as<CSTDeclaration>(function->syntaxNode);
    SLANG_ASSERT(declaration);
    const SyntaxTree& tree = *function->tree;
    const CSTList<CSTModifier> modifiers = declaration->modifiers;
    for (Index i = 0; i < modifiers.getCount(); i++)
    {
        auto fixityModifier = as<CSTFixityModifier>(modifiers[i]);
        if (!fixityModifier)
            continue;
        const UnownedStringSlice keyword = getSpellingOrEmpty(tree, fixityModifier->keyword);
        if (keyword == UnownedStringSlice("prefix"))
            return OperatorFixity::Prefix;

        // The syntax has two fixity modifiers, `prefix` and `postfix`.
        //
        SLANG_ASSERT(keyword == UnownedStringSlice("postfix"));
        return OperatorFixity::Postfix;
    }
    return OperatorFixity::Infix;
}

bool doesFunctionStateDiscardableResult(const DeclBinding* function)
{
    return doesDeclarationStateAttributeWithName(function, "DiscardableResult");
}

bool doesFunctionStateMutating(const DeclBinding* function)
{
    return doesDeclarationStateAttributeWithName(function, "mutating");
}

bool doesInterfaceStateSealed(const DeclBinding* interfaceDeclaration)
{
    return doesDeclarationStateAttributeWithName(interfaceDeclaration, "sealed");
}

const DeclBinding* getBindingOfModuleOfDeclaration(const DeclBinding* binding)
{
    // The binding of a module is the one binding that no scope holds, and the owner of
    // each scope leads to it.
    //
    const DeclBinding* module = binding;
    while (module->scope)
        module = module->scope->owner->binding;
    return module;
}

KnownOperation findKnownOperationOfFunction(const DeclBinding* function)
{
    // The node of a function is its declaration, which holds its attributes among its
    // modifiers. Only the first attribute with the name counts.
    //
    auto declaration = as<CSTDeclaration>(function->syntaxNode);
    SLANG_ASSERT(declaration);
    const SyntaxTree& tree = *function->tree;
    const CSTAttribute* attribute = nullptr;
    const CSTList<CSTModifier> modifiers = declaration->modifiers;
    for (Index i = 0; i < modifiers.getCount(); i++)
    {
        attribute = asAttributeWithName(tree, modifiers[i], "KnownSemantics");
        if (attribute)
            break;
    }
    if (!attribute)
        return KnownOperation::None;

    // A function names an operation only with an argument list of one string literal.
    // We compare the spelling between the quotation marks without decoding an escape,
    // because no known operation has a name that needs one.
    //
    UnownedStringSlice nameOfOperation;
    if (!tryGetSpellingInsideSoleStringLiteralArgument(tree, attribute, nameOfOperation))
        return KnownOperation::None;

    struct NamedOperation
    {
        const char* name;
        KnownOperation operation;
    };
    static const NamedOperation kNamedOperations[] = {
        {"add", KnownOperation::Add},
        {"subtract", KnownOperation::Subtract},
        {"multiply", KnownOperation::Multiply},
        {"divide", KnownOperation::Divide},
        {"remainder", KnownOperation::Remainder},
        {"negate", KnownOperation::Negate},
    };
    for (const NamedOperation& namedOperation : kNamedOperations)
    {
        if (nameOfOperation == UnownedStringSlice(namedOperation.name))
            return namedOperation.operation;
    }
    return KnownOperation::None;
}

bool tryComputeKnownOperation(
    KnownOperation operation,
    ConstArrayView<int64_t> operands,
    int64_t& outResult)
{
    // We compute with `MathIntOps`, the arithmetic with which the passes over the IR
    // fold the same operations, so that the front end and those passes give one result
    // for one operation. That arithmetic wraps a result that overflows, and flags a
    // result that is undefined or that depends on the target.
    //
    SLANG_ASSERT(operation != KnownOperation::None);
    const MathIntType type = MathIntType::Int32Type;
    const bool isUnaryOperation = operation == KnownOperation::Negate;
    SLANG_ASSERT(operands.getCount() == (isUnaryOperation ? 1 : 2));
    const MathIntValue first = MathIntValue::constructFromValue(type, operands[0]);
    MathIntResult result;
    if (isUnaryOperation)
    {
        result = MathIntOps::neg(type, first);
    }
    else
    {
        const MathIntValue second = MathIntValue::constructFromValue(type, operands[1]);
        switch (operation)
        {
        case KnownOperation::Add:
            result = MathIntOps::add(type, first, second);
            break;

        case KnownOperation::Subtract:
            result = MathIntOps::sub(type, first, second);
            break;

        case KnownOperation::Multiply:
            result = MathIntOps::mul(type, first, second);
            break;

        case KnownOperation::Divide:
            result = MathIntOps::div(type, first, second);
            break;

        case KnownOperation::Remainder:
            result = MathIntOps::rem(type, first, second);
            break;

        default:
            SLANG_UNREACHABLE("a known operation with two operands that we do not compute");
        }
    }

    // The operation gives no value when the result is undefined, as the quotient of a
    // division by zero is, or when it depends on the target, as the quotient of the
    // least integer and -1 does.
    //
    const unsigned flagsOfNoValue = MathIntResult::Undefined | MathIntResult::TargetDefined;
    if (result.flags & flagsOfNoValue)
        return false;
    outResult = result.value.getSignedValue();
    return true;
}

const DeclBinding* getTypeParamOfWitnessParam(const DeclBinding* witnessParam)
{
    // The node of the witness parameter of a constraint is the clause that states
    // the constraint, and the node of the type parameter that states it holds that
    // clause.
    //
    SLANG_ASSERT(witnessParam->content->contentClass == DeclContentClass::WitnessParam);
    SLANG_ASSERT(!isSelfWitnessParam(witnessParam));
    SLANG_ASSERT(!isWitnessParamOfWhereClause(witnessParam));
    for (const DeclBinding* parameter : witnessParam->scope->bindings)
    {
        auto typeParameter = as<CSTGenericTypeParameter>(parameter->syntaxNode);
        if (!typeParameter)
            continue;
        if (typeParameter->typeAscription == witnessParam->syntaxNode)
            return parameter;
    }
    SLANG_UNREACHABLE("a witness parameter that no type parameter of its scope states");
}

const DeclBinding* findWitnessParamOfTypeParam(const DeclBinding* typeParam)
{
    SLANG_ASSERT(typeParam->content->contentClass == DeclContentClass::GenericTypeParam);
    auto typeParameter = as<CSTGenericTypeParameter>(typeParam->syntaxNode);
    SLANG_ASSERT(typeParameter);
    if (!typeParameter->typeAscription)
        return nullptr;

    // Collection creates a witness parameter for each type parameter that states a
    // constraint, in the scope of the type parameter, with the clause that states the
    // constraint as its node.
    //
    for (const DeclBinding* parameter : typeParam->scope->bindings)
    {
        if (parameter->syntaxNode == typeParameter->typeAscription)
            return parameter;
    }
    SLANG_UNREACHABLE("a constraint of a type parameter without a witness parameter");
}

CSTList<CSTRequirementClause> getRequirementClausesOfDeclaration(const CSTNode* declaration)
{
    switch (declaration->nodeClass)
    {
    case CSTNodeClass::StructDeclaration:
        return static_cast<const CSTStructDeclaration*>(declaration)->requirements;

    case CSTNodeClass::InterfaceDeclaration:
        return static_cast<const CSTInterfaceDeclaration*>(declaration)->requirements;

    case CSTNodeClass::EnumDeclaration:
        return static_cast<const CSTEnumDeclaration*>(declaration)->requirements;

    case CSTNodeClass::TypeAliasDeclaration:
        return static_cast<const CSTTypeAliasDeclaration*>(declaration)->requirements;

    case CSTNodeClass::ExtensionDeclaration:
        return static_cast<const CSTExtensionDeclaration*>(declaration)->requirements;

    case CSTNodeClass::AssociatedTypeDeclaration:
        return static_cast<const CSTAssociatedTypeDeclaration*>(declaration)->requirements;

    // A declaration with a function signature states its requirement clauses there.
    //
    case CSTNodeClass::FunctionDeclaration:
        return static_cast<const CSTFunctionDeclaration*>(declaration)->signature->requirements;

    case CSTNodeClass::EntryPointDeclaration:
        return static_cast<const CSTEntryPointDeclaration*>(declaration)->signature->requirements;

    case CSTNodeClass::ConstructorDeclaration:
        return static_cast<const CSTConstructorDeclaration*>(declaration)->signature->requirements;

    case CSTNodeClass::SubscriptDeclaration:
        return static_cast<const CSTSubscriptDeclaration*>(declaration)->signature->requirements;

    // The grammar gives no other declaration a requirement clause.
    //
    default:
        return CSTList<CSTRequirementClause>();
    }
}

bool doesClauseStateConformanceProposition(const CSTRequirementClause* clause)
{
    auto whereClause = as<CSTWhereClause>(clause);
    SLANG_ASSERT(whereClause);
    return is<CSTConformanceProposition>(whereClause->proposition);
}

bool doesDeclarationStateWhereClauseWithoutWitnessParam(const DeclBinding* binding)
{
    const CSTList<CSTRequirementClause> clauses =
        getRequirementClausesOfDeclaration(binding->syntaxNode);

    // Collection creates the witness parameters of `where` clauses in the parameter
    // scope of a generic content, so no clause of a declaration without generic
    // parameters has one.
    //
    if (binding->content->contentClass != DeclContentClass::Generic)
        return clauses.getCount() != 0;
    for (Index i = 0; i < clauses.getCount(); i++)
    {
        if (!doesClauseStateConformanceProposition(clauses[i]))
            return true;
    }
    return false;
}

/// Get the number of conformance requirements with which `bindings`, the bindings of
/// the member scope of an interface, begin.
///
static Index getCountOfLeadingConformanceRequirements(ConstArrayView<const DeclBinding*> bindings)
{
    Index count = 0;
    for (const DeclBinding* binding : bindings)
    {
        if (binding->content->contentClass != DeclContentClass::ConformanceRequirement)
            break;
        count++;
    }
    return count;
}

bool isConformanceRequirementOfBaseOfInterface(const DeclBinding* requirement)
{
    // The conformance requirements of the bases of an interface are the first
    // bindings of its member scope, and every other conformance requirement stands
    // after an associated type.
    //
    SLANG_ASSERT(requirement->content->contentClass == DeclContentClass::ConformanceRequirement);
    const ConstArrayView<const DeclBinding*> bindings = requirement->scope->bindings;
    const Index indexOfRequirement = bindings.indexOf(requirement);
    SLANG_ASSERT(indexOfRequirement != -1);
    return indexOfRequirement < getCountOfLeadingConformanceRequirements(bindings);
}

ConstArrayView<const DeclBinding*> getConformanceRequirementsOfBasesOfInterface(
    const DeclContent* interfaceContent)
{
    SLANG_ASSERT(interfaceContent->contentClass == DeclContentClass::Interface);
    const ConstArrayView<const DeclBinding*> bindings = interfaceContent->memberScope->bindings;
    return bindings.head(getCountOfLeadingConformanceRequirements(bindings));
}

const DeclBinding* getAssociatedTypeOfConformanceRequirement(const DeclBinding* requirement)
{
    // The conformance requirements of an associated type stand right after the
    // associated type, in the order of its bases, so the associated type is the last
    // binding of its class before the requirement.
    //
    SLANG_ASSERT(requirement->content->contentClass == DeclContentClass::ConformanceRequirement);
    const DeclBinding* associatedType = nullptr;
    for (const DeclBinding* binding : requirement->scope->bindings)
    {
        if (binding == requirement)
            break;
        if (binding->content->contentClass == DeclContentClass::AssociatedType)
            associatedType = binding;
    }
    SLANG_ASSERT(associatedType);
    return associatedType;
}

const DeclBinding* getDeclarationThatStatesConformanceRequirement(const DeclBinding* requirement)
{
    if (isConformanceRequirementOfBaseOfInterface(requirement))
        return requirement->scope->owner->binding;
    return getAssociatedTypeOfConformanceRequirement(requirement);
}

ConstArrayView<const DeclBinding*> getConformanceRequirementsOfAssociatedType(
    const DeclBinding* associatedType)
{
    // The conformance requirements of an associated type stand right after the
    // associated type, in the order of its bases, so they are the bindings of their
    // class that follow the associated type without another binding in between.
    //
    SLANG_ASSERT(associatedType->content->contentClass == DeclContentClass::AssociatedType);
    const ConstArrayView<const DeclBinding*> bindings = associatedType->scope->bindings;
    const Index indexOfAssociatedType = bindings.indexOf(associatedType);
    SLANG_ASSERT(indexOfAssociatedType != -1);
    const Index beginIndex = indexOfAssociatedType + 1;
    Index endIndex = beginIndex;
    for (; endIndex < bindings.getCount(); endIndex++)
    {
        const DeclContentClass contentClass = bindings[endIndex]->content->contentClass;
        if (contentClass != DeclContentClass::ConformanceRequirement)
            break;
    }
    return makeConstArrayView(bindings.getBuffer() + beginIndex, endIndex - beginIndex);
}

ConstArrayView<const DeclBinding*> getRequirementsOfInterface(const DeclContent* interfaceContent)
{
    SLANG_ASSERT(interfaceContent->contentClass == DeclContentClass::Interface);
    return interfaceContent->memberScope->bindings;
}

bool isRequirementOfInterface(const DeclBinding* binding)
{
    // The binding of a module lies in no scope. An interface also owns the scope of
    // its conforming type and of its self witness parameter, which are no
    // requirements.
    //
    const Scope* scope = binding->scope;
    if (!scope)
        return false;
    const DeclContent* owner = scope->owner;
    if (owner->contentClass != DeclContentClass::Interface)
        return false;
    return scope == owner->memberScope;
}

bool isContentClassOfVariable(DeclContentClass contentClass)
{
    // A variable that a statement declares has a class of its own, outside `Var`,
    // because no analysis computes a fact about it.
    //
    if (contentClass == DeclContentClass::LocalBinding)
        return true;
    return isSameOrContainedClass(contentClass, DeclContentClass::Var);
}

bool isOverloadable(const DeclBinding* binding)
{
    return getDeclContentClassInfo(getLeafContent(binding)->contentClass).isOverloadable;
}

/// Does the declaration of `binding` carry the modifier `static`?
///
static bool hasStaticModifier(const DeclBinding* binding)
{
    auto declaration = as<CSTDeclaration>(binding->syntaxNode);
    SLANG_ASSERT(declaration);
    for (Index i = 0; i < declaration->modifiers.getCount(); i++)
    {
        if (is<CSTStaticModifier>(declaration->modifiers[i]))
            return true;
    }
    return false;
}

InstanceSource getInstanceSourceOfCallable(const DeclBinding* binding)
{
    // The callables are the declarations that have a body to check.
    //
    const DeclContentClass leafClass = getLeafContent(binding)->contentClass;
    SLANG_ASSERT(doesContentClassHaveAnalysis(leafClass, Analysis::Body));
    if (leafClass == DeclContentClass::Constructor)
        return InstanceSource::Result;

    // A member of a module has no instance to be called on, and neither has a member
    // of a type when the member carries the modifier `static`.
    //
    if (binding->scope->owner->contentClass == DeclContentClass::Module)
        return InstanceSource::None;
    if (hasStaticModifier(binding))
        return InstanceSource::None;
    return InstanceSource::Receiver;
}

SourceRange getRangeToReport(const DeclBinding* binding)
{
    // The name of a declaration is the best single token to point at. The whole
    // declaration can run over many lines, so for a declaration without a name we point
    // at its first token after the modifiers, which is its keyword.
    //
    const SyntaxTree& tree = *binding->tree;
    if (binding->nameToken != kNoToken)
        return getRangeOfToken(tree, binding->nameToken);

    // Seven kinds of binding have a node that is not of a class of declarations:
    //
    // - A generic parameter
    // - The witness parameter of a constraint, whose node is the clause that states
    //   the constraint
    // - A module without a `module` declaration, whose node is its first source unit
    // - A conformance, whose node is the term of a base of a nominal type declaration
    //   or of an extension
    // - A conformance requirement, whose node is the term of a base of an interface
    //   or of an associated type
    // - The conforming type of an interface, whose node is the body of the interface
    // - The self witness parameter of an interface, whose node is the body of the
    //   interface as well
    //
    // None of these nodes has modifiers before its first token.
    //
    const CSTDeclaration* declaration = as<CSTDeclaration>(binding->syntaxNode);
    if (!declaration)
        return getRangeOfToken(tree, binding->syntaxNode->firstToken);
    return getRangeOfToken(tree, getFirstTokenAfterModifiers(declaration));
}

} // namespace SlangRemastered
