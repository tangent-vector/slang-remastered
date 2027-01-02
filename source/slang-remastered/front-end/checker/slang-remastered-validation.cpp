// slang-remastered-validation.cpp
#include "slang-remastered/front-end/checker/slang-remastered-validation.h"

#include "slang-remastered/front-end/checker/slang-remastered-collection.h"
#include "slang-remastered/front-end/cst/slang-remastered-cst-classes.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

//
// # Validation of Declarations
//
// This file implements the validation of the declarations of a module, which
// `checker.md` describes.
//
// The grammar of the language is liberal: it takes any modifier on any declaration, and
// any declaration in any body. The rules that say what is allowed are data, in the
// schema `slang-remastered-validation-defs.lua`, and they deny by default. This file
// has two parts:
//
// - The tables that text templates generate from the schema, and the functions that
//   look a rule up in them
// - A walk over the scopes of a module, which judges each binding by the rule for its
//   content class and for the content class of the owner of its scope
//
// A rule can only speak of the class of a modifier. Two rules of the language speak of
// the rate that a rate modifier names, and the walk checks them apart from the tables:
// the rate of a variable declaration has to give its keyword a category, and the rate
// of a parameter has to be one that a parameter of an entry point can have.
//
// The grammar is liberal about the parts of a declaration as well: it gives an entry
// point, a constructor and a subscript the signature of a function, for one. The rules
// that say which parts a declaration of each kind takes are few and unlike one another,
// so `validateForm` holds them as code, one case for each kind of declaration.
//

namespace SlangRemastered
{

namespace
{

//
// ## The Tables
//

/// A set of modifier classes, with one bit for `CSTNodeClass::Modifier` and for each
/// node class that it contains.
///
using ModifierClassSet = uint32_t;

static_assert(CSTModifier::kContainedClassCount < 32, "a set has a bit for each modifier class");

/// Get the set that holds the modifier class `modifierClass`, and no other.
///
constexpr ModifierClassSet getSetOfModifierClass(CSTNodeClass modifierClass)
{
    return ModifierClassSet(1) << (uint32_t(modifierClass) - uint32_t(CSTNodeClass::Modifier));
}

/// A rule for the declarations that have a binding: where a declaration of one content
/// class may stand, and which modifiers it may or must carry there.
///
struct PlacementRule
{
    /// The rule applies to a declaration whose leaf content has this class, or a class
    /// that it contains.
    ///
    DeclContentClass contentClass;

    /// The rule applies to a declaration in a scope whose owner has this class, or a
    /// class that it contains.
    ///
    DeclContentClass ownerClass;

    /// The classes of the modifiers that the declaration may carry.
    ///
    ModifierClassSet allowedModifiers;

    /// The classes of the modifiers that the declaration must carry, each of which is
    /// in `allowedModifiers` as well.
    ///
    ModifierClassSet requiredModifiers;
};

/// A rule for a declaration of the head of a source unit, which has no binding.
///
struct HeadRule
{
    /// The node class of the declaration.
    ///
    CSTNodeClass nodeClass;

    /// The classes of the modifiers that the declaration may carry.
    ///
    ModifierClassSet allowedModifiers;
};

/// The text that a diagnostic shows for a modifier that a declaration lacks.
///
struct RequiredModifierSpelling
{
    /// The node class of the modifier.
    ///
    CSTNodeClass modifierClass;

    /// The text that names a modifier of the class in a message, such as `static`.
    ///
    const char* spelling;
};

// clang-format off
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/checker/slang-remastered-validation-defs.lua")
%
% -- The C++ expression for the set of the modifier classes with the names `names`.
% local function getSetExpr(names)
%     if #names == 0 then
%         return "0"
%     end
%     local sets = {}
%     for _, name in ipairs(names) do
%         table.insert(sets, "getSetOfModifierClass(CSTNodeClass::" .. name .. ")")
%     end
%     return table.concat(sets, " | ")
% end

/// The placement rules of the schema. No two of them apply to the same declaration.
///
const PlacementRule kPlacementRules[] = {
% for _, rule in ipairs(schema.placementRules) do
    {
        DeclContentClass::$(rule.class),
        DeclContentClass::$(rule.owner),
        $(getSetExpr(rule.allowed)),
        $(getSetExpr(rule.required)),
    },
% end
};

/// The rules of the schema for the declarations of the head of a source unit.
///
const HeadRule kHeadRules[] = {
% for _, rule in ipairs(schema.headRules) do
    {CSTNodeClass::$(rule.nodeClass), $(getSetExpr(rule.allowed))},
% end
};

/// The exclusive modifier classes of the schema.
///
const CSTNodeClass kExclusiveModifierClasses[] = {
% for _, name in ipairs(schema.exclusiveModifierClasses) do
    CSTNodeClass::$(name),
% end
};

/// The spelling of each modifier class that some placement rule requires.
///
const RequiredModifierSpelling kSpellingsOfRequiredModifiers[] = {
% for _, entry in ipairs(schema.spellingsOfRequiredModifiers) do
    {CSTNodeClass::$(entry.modifierClass), "$(entry.spelling)"},
% end
};
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/checker/slang-remastered-validation.cpp.fiddle"
#endif // FIDDLE END
// clang-format on

/// Get the placement rule for a declaration whose leaf content has the class
/// `contentClass`, in a scope whose owner has the class `ownerClass`.
///
/// Returns null when no rule applies, which means that the declaration may not stand in
/// that scope.
///
const PlacementRule* findPlacementRule(DeclContentClass contentClass, DeclContentClass ownerClass)
{
    for (const PlacementRule& rule : kPlacementRules)
    {
        if (!isSameOrContainedClass(contentClass, rule.contentClass))
            continue;
        if (!isSameOrContainedClass(ownerClass, rule.ownerClass))
            continue;
        return &rule;
    }
    return nullptr;
}

/// Get the rule for a declaration of the head of a source unit that has the node class
/// `nodeClass`.
///
/// Returns null when `nodeClass` is not the class of such a declaration.
///
const HeadRule* findHeadRule(CSTNodeClass nodeClass)
{
    // The schema has a rule for each class that `isHeadDeclaration` accepts, and for
    // no other class.
    //
    for (const HeadRule& rule : kHeadRules)
    {
        if (rule.nodeClass != nodeClass)
            continue;
        SLANG_ASSERT(isHeadDeclaration(nodeClass));
        return &rule;
    }
    SLANG_ASSERT(!isHeadDeclaration(nodeClass));
    return nullptr;
}

/// Does a modifier of the class `firstClass` exclude a modifier of the class
/// `secondClass` from the same declaration?
///
bool doModifierClassesExcludeEachOther(CSTNodeClass firstClass, CSTNodeClass secondClass)
{
    // A declaration may carry at most one modifier of an exclusive class, so two
    // modifiers exclude each other when one exclusive class is, or contains, the
    // classes of both.
    //
    for (CSTNodeClass exclusiveClass : kExclusiveModifierClasses)
    {
        if (!isSameOrContainedClass(firstClass, exclusiveClass))
            continue;
        if (!isSameOrContainedClass(secondClass, exclusiveClass))
            continue;
        return true;
    }
    return false;
}

//
// ## The Walk
//

/// Get the text of the tokens of `node`, a node of `tree`, one directly after another.
///
String getTextOfTokens(const SyntaxTree& tree, const CSTNode* node)
{
    StringBuilder text;
    for (TokenIndex token = node->firstToken; token <= node->lastToken; token++)
        text.append(getSpellingOrEmpty(tree, token));
    return text.produceString();
}

/// The walk that validates the declarations of one module.
///
class DeclarationValidator
{
public:
    explicit DeclarationValidator(DiagnosticSink* sink)
        : m_sink(sink)
    {
    }

    void validateHeadDeclarations(const SyntaxTree& tree);
    void validateScopesOfContent(const DeclContent* content);

private:
    void validateScope(const Scope* scope);
    void validateNamesOfScope(const Scope* scope);
    void validateDeclaration(const DeclBinding* binding);
    void reportVariableWithoutCategory(const DeclBinding* binding);
    ModifierClassSet validateModifiers(
        const SyntaxTree& tree,
        CSTList<CSTModifier> modifiers,
        ModifierClassSet allowedModifiers);
    void validateRatesOfParameter(
        const SyntaxTree& tree,
        CSTList<CSTModifier> modifiers,
        ModifierClassSet allowedModifiers);
    void validateForm(
        const DeclBinding* binding,
        const CSTDeclaration* declaration,
        ModifierClassSet carriedModifiers);
    void validateFixityOfFunction(
        const SyntaxTree& tree,
        const CSTFunctionDeclaration* function,
        ModifierClassSet carriedModifiers);
    void reportResultType(
        const SyntaxTree& tree,
        const CSTFunctionSignature* signature,
        const char* description);
    void reportEffectClauses(
        const SyntaxTree& tree,
        const CSTFunctionSignature* signature,
        const char* description);

    /// The sink that receives the diagnostics.
    ///
    DiagnosticSink* m_sink;
};

/// Validate the modifiers of each declaration of the head of the source unit of `tree`.
///
void DeclarationValidator::validateHeadDeclarations(const SyntaxTree& tree)
{
    // We judge each declaration of these node classes that stands directly in the
    // source unit, one that follows other declarations included. The parser has
    // already reported one that stands anywhere else, and we say nothing more about it.
    //
    const CSTList<CSTDeclaration> declarations = tree.root->declarations;
    for (Index i = 0; i < declarations.getCount(); i++)
    {
        const CSTDeclaration* declaration = declarations[i];
        const HeadRule* rule = findHeadRule(declaration->nodeClass);
        if (!rule)
            continue;
        validateModifiers(tree, declaration->modifiers, rule->allowedModifiers);
    }
}

/// Validate each declaration that has its binding in a scope of `content`, or beneath
/// one.
///
void DeclarationValidator::validateScopesOfContent(const DeclContent* content)
{
    // A content holds up to two scopes of its own, and a generic content holds the
    // content that it wraps, which has scopes as well.
    //
    if (content->parameterScope)
        validateScope(content->parameterScope);
    if (content->memberScope)
        validateScope(content->memberScope);
    if (content->innerContent)
        validateScopesOfContent(content->innerContent);
}

/// Validate each declaration that has its binding in `scope`, or beneath it.
///
void DeclarationValidator::validateScope(const Scope* scope)
{
    for (const DeclBinding* binding : scope->bindings)
    {
        validateDeclaration(binding);
        validateScopesOfContent(binding->content);
    }
    validateNamesOfScope(scope);
}

/// Report each declaration of `scope` whose name an earlier declaration of the scope
/// has taken, unless every declaration of the scope with that name is overloadable.
///
void DeclarationValidator::validateNamesOfScope(const Scope* scope)
{
    // The list by name holds the declarations with one name as a run of consecutive
    // bindings, in the order of their declarations. We look at one run after another.
    //
    const ConstArrayView<const DeclBinding*> bindings = scope->bindingsByName;
    Index runStart = 0;
    while (runStart < bindings.getCount())
    {
        const UnownedStringSlice name = bindings[runStart]->name;
        bool isEveryDeclarationOverloadable = true;
        Index runEnd = runStart;
        while (runEnd < bindings.getCount())
        {
            if (bindings[runEnd]->name != name)
                break;
            if (!isOverloadable(bindings[runEnd]))
                isEveryDeclarationOverloadable = false;
            runEnd++;
        }

        // Overloadable declarations can share a name, because a call chooses among
        // them by its arguments. A declaration of any other kind needs its name to
        // itself, so we report every declaration of such a run after the first.
        //
        if (!isEveryDeclarationOverloadable)
        {
            for (Index i = runStart + 1; i < runEnd; i++)
            {
                m_sink->diagnose(Diagnostics::Redeclaration{
                    .decl = getRangeToReport(bindings[i]),
                    .declText = String(name)});
            }
        }
        runStart = runEnd;
    }
}

/// Validate the declaration of `binding`: the scope in which it stands, its modifiers,
/// the rate of a variable or of a parameter, and, through `validateForm`, its parts.
///
/// `binding` must not be the binding of a module.
///
void DeclarationValidator::validateDeclaration(const DeclBinding* binding)
{
    const SyntaxTree& tree = *binding->tree;
    const DeclContentClass contentClass = getLeafContent(binding)->contentClass;
    const DeclContentClass ownerClass = binding->scope->owner->contentClass;
    const DeclContentClassInfo& classInfo = getDeclContentClassInfo(contentClass);
    const DeclContentClassInfo& ownerInfo = getDeclContentClassInfo(ownerClass);

    // The rules speak of the category of a variable. Where the keyword and the rate
    // modifier of a variable declaration state none, no rule applies, and what is wrong
    // with the declaration is its rate.
    //
    if (contentClass == DeclContentClass::ErrorVar)
    {
        reportVariableWithoutCategory(binding);
        return;
    }

    // Without a rule for the two classes, the declaration may not stand in its scope.
    // We then say nothing about its modifiers, because only a rule could tell which of
    // them are allowed.
    //
    const PlacementRule* rule = findPlacementRule(contentClass, ownerClass);
    if (!rule)
    {
        // Only a declaration body, or a module, can hold a declaration of a class that
        // its owner does not expect, and each class with such a scope has a description
        // as a container.
        //
        SLANG_ASSERT(ownerInfo.descriptionAsContainer);
        m_sink->diagnose(Diagnostics::DeclNotAllowedInContext{
            .childKind = classInfo.description,
            .parentKind = ownerInfo.descriptionAsContainer,
            .decl = getRangeToReport(binding)});
        return;
    }

    // Only a node of a class of declarations has modifiers. The node of a generic
    // parameter is of another class, and the rule for it lists no modifier.
    //
    const CSTDeclaration* declaration = as<CSTDeclaration>(binding->syntaxNode);
    if (!declaration)
        return;

    const ModifierClassSet carriedModifiers =
        validateModifiers(tree, declaration->modifiers, rule->allowedModifiers);

    // Each modifier class that the rule requires has a spelling, which is what we show
    // for a modifier that the declaration lacks.
    //
    const ModifierClassSet missingModifiers = rule->requiredModifiers & ~carriedModifiers;
    for (const RequiredModifierSpelling& requiredModifier : kSpellingsOfRequiredModifiers)
    {
        if ((missingModifiers & getSetOfModifierClass(requiredModifier.modifierClass)) == 0)
            continue;

        SLANG_ASSERT(ownerInfo.descriptionAsContainer);
        m_sink->diagnose(Diagnostics::DeclNeedsModifierInContext{
            .childKind = classInfo.description,
            .requiredModifier = requiredModifier.spelling,
            .parentKind = ownerInfo.descriptionAsContainer,
            .decl = getRangeToReport(binding)});
    }

    // The rate of a variable declaration decided its category, which the rule already
    // covers. A parameter has the same content class whatever its rate, so we check the
    // rate itself.
    //
    if (is<CSTParameterDeclaration>(declaration))
        validateRatesOfParameter(tree, declaration->modifiers, rule->allowedModifiers);

    // The rules so far judged where the declaration stands and what it carries. The
    // rest judge the parts of the declaration itself.
    //
    validateForm(binding, declaration, carriedModifiers);
}

/// Report each part of the declaration of `binding` that a declaration of its kind
/// cannot have, and each part that such a declaration needs and this one lacks.
///
/// `declaration` is the syntax node of `binding`, and `carriedModifiers` is the set of
/// the classes of its modifiers that are of an allowed class. The declaration must
/// stand in a scope in which a placement rule allows it.
///
void DeclarationValidator::validateForm(
    const DeclBinding* binding,
    const CSTDeclaration* declaration,
    ModifierClassSet carriedModifiers)
{
    const SyntaxTree& tree = *binding->tree;
    const DeclContentClass contentClass = getLeafContent(binding)->contentClass;
    const char* description = getDeclContentClassInfo(contentClass).description;

    switch (declaration->nodeClass)
    {
    // The grammar gives an entry point the signature and the name of a function. The
    // language gives it no effects and no result, because an entry point returns its
    // results through its parameters, and it requires the name to be an identifier.
    //
    case CSTNodeClass::EntryPointDeclaration:
        {
            auto node = static_cast<const CSTEntryPointDeclaration*>(declaration);
            reportResultType(tree, node->signature, description);
            reportEffectClauses(tree, node->signature, description);

            // The parser has reported an entry point that lacks its name.
            //
            if (node->name == kNoToken)
                return;
            if (tree.tokenList->tokens[node->name].getKind() != LexemeKind::Identifier)
            {
                m_sink->diagnose(Diagnostics::EntryPointNameNotIdentifier{
                    .name = getRangeOfToken(tree, node->name)});
            }
            return;
        }

    case CSTNodeClass::FunctionDeclaration:
        validateFixityOfFunction(
            tree,
            static_cast<const CSTFunctionDeclaration*>(declaration),
            carriedModifiers);
        return;

    // A constructor yields a value of the type that it is a member of, so its
    // signature states no result type.
    //
    case CSTNodeClass::ConstructorDeclaration:
        {
            auto node = static_cast<const CSTConstructorDeclaration*>(declaration);
            reportResultType(tree, node->signature, description);
            return;
        }

    // The result type of a subscript is the type of the element that its accessors
    // read and write, which nothing else states.
    //
    case CSTNodeClass::SubscriptDeclaration:
        {
            auto node = static_cast<const CSTSubscriptDeclaration*>(declaration);
            if (!node->signature->resultType)
            {
                m_sink->diagnose(
                    Diagnostics::SubscriptNeedsResultType{.subscript = getRangeToReport(binding)});
            }
            return;
        }

    // In the new language an extension only makes a type conform to interfaces: its
    // members are there to satisfy them, and add nothing to the members that code finds
    // in the type. An extension without a bases clause therefore adds nothing.
    //
    case CSTNodeClass::ExtensionDeclaration:
        {
            auto node = static_cast<const CSTExtensionDeclaration*>(declaration);
            if (!node->bases)
            {
                m_sink->diagnose(
                    Diagnostics::ExtensionNeedsConformance{.extension = getRangeToReport(binding)});
            }
            return;
        }

    case CSTNodeClass::VariableDeclaration:
        {
            auto node = static_cast<const CSTVariableDeclaration*>(declaration);
            switch (contentClass)
            {
            // A field states its type: the language does not take the type of a field
            // from an initial value.
            //
            case DeclContentClass::Field:
                if (!node->typeAscription)
                {
                    m_sink->diagnose(
                        Diagnostics::FieldNeedsType{.name = getRangeToReport(binding)});
                }
                return;

            // The strands of a group share the storage of a group-shared variable, and
            // no code runs once for the group before they start. An initial value would
            // be one that each strand stores when it starts, over what another strand
            // has written by then. The language therefore allows such a variable no
            // initial value, as the legacy language does.
            //
            case DeclContentClass::GroupSharedVar:
                if (node->initialValue)
                {
                    m_sink->diagnose(Diagnostics::CannotHaveInitializer{
                        .reason = "a variable of the rate '@Group'",
                        .decl = getRangeToReport(binding),
                        .declText = String(binding->name)});
                }
                return;

            // No rule speaks of the parts of a variable of any other kind.
            //
            default:
                return;
            }
        }

    // The grammar reads two identifiers before the `:` of a parameter as an external
    // label and a name. The language has no labelled arguments, so it allows no label.
    // A parameter of the legacy language, which states its type before its name, reads
    // as one with a label as well, which is why the diagnostic says where a type
    // belongs.
    //
    case CSTNodeClass::ParameterDeclaration:
        {
            auto node = static_cast<const CSTParameterDeclaration*>(declaration);
            if (node->externalLabel != kNoToken)
            {
                m_sink->diagnose(Diagnostics::ExternalLabelNotAllowed{
                    .label = String(getSpellingOrEmpty(tree, node->externalLabel)),
                    .name = String(getSpellingOrEmpty(tree, node->name)),
                    .location = getRangeOfToken(tree, node->externalLabel)});
            }
            return;
        }

    // No rule speaks of the parts of a declaration of any other kind.
    //
    default:
        return;
    }
}

/// Report the result type clause of `signature`, when it has one, as a part that a
/// declaration with the description `description` cannot have.
///
void DeclarationValidator::reportResultType(
    const SyntaxTree& tree,
    const CSTFunctionSignature* signature,
    const char* description)
{
    if (!signature->resultType)
        return;
    m_sink->diagnose(Diagnostics::DeclCannotHaveResultType{
        .childKind = description,
        .resultType = getRangeOfNode(tree, signature->resultType)});
}

/// Report each effect clause of `signature` as a part that a declaration with the
/// description `description` cannot have.
///
void DeclarationValidator::reportEffectClauses(
    const SyntaxTree& tree,
    const CSTFunctionSignature* signature,
    const char* description)
{
    const CSTList<CSTEffectClause> effects = signature->effects;
    for (Index i = 0; i < effects.getCount(); i++)
    {
        m_sink->diagnose(Diagnostics::DeclCannotHaveEffectClause{
            .childKind = description,
            .clause = getRangeOfNode(tree, effects[i])});
    }
}

/// Is `function` an operator function with one parameter?
///
/// `function` is a node of `tree`.
///
bool isOperatorFunctionWithOneParameter(
    const SyntaxTree& tree,
    const CSTFunctionDeclaration* function)
{
    // The name of a function is an identifier or an operator, and a function that
    // lacks its name is no operator function.
    //
    if (function->name == kNoToken)
        return false;
    if (tree.tokenList->tokens[function->name].getKind() == LexemeKind::Identifier)
        return false;
    return function->signature->parameters->parameters.getCount() == 1;
}

/// Report a function that needs a fixity modifier and has none, and each fixity
/// modifier of a function that takes none.
///
/// `function` is a node of `tree`, and `carriedModifiers` is the set of the classes of
/// its modifiers that are of an allowed class.
///
void DeclarationValidator::validateFixityOfFunction(
    const SyntaxTree& tree,
    const CSTFunctionDeclaration* function,
    ModifierClassSet carriedModifiers)
{
    // An operator function with one parameter is written before its operand or after
    // it, and only a fixity modifier says which. An operator function with two
    // parameters is written between its operands, and a function with an identifier
    // for a name is called by that name, so neither has a fixity to state.
    //
    const bool needsFixity = isOperatorFunctionWithOneParameter(tree, function);
    const bool hasFixity =
        (carriedModifiers & getSetOfModifierClass(CSTNodeClass::FixityModifier)) != 0;
    if (needsFixity == hasFixity)
        return;
    if (needsFixity)
    {
        m_sink->diagnose(Diagnostics::OperatorFunctionNeedsFixity{
            .name = getRangeOfToken(tree, function->name)});
        return;
    }

    const CSTList<CSTModifier> modifiers = function->modifiers;
    for (Index i = 0; i < modifiers.getCount(); i++)
    {
        const CSTModifier* modifier = modifiers[i];
        if (!is<CSTFixityModifier>(modifier))
            continue;
        m_sink->diagnose(Diagnostics::ModifierNotAllowed{
            .modifier = getRangeOfNode(tree, modifier),
            .modifierText = getTextOfTokens(tree, modifier)});
    }
}

/// Report what is wrong with the rate modifier of the variable declaration of `binding`,
/// whose keyword and rate modifier state no category.
///
void DeclarationValidator::reportVariableWithoutCategory(const DeclBinding* binding)
{
    const SyntaxTree& tree = *binding->tree;
    const CSTDeclaration* declaration = static_cast<const CSTDeclaration*>(binding->syntaxNode);
    const VariableClassification category = classifyVariable(tree, declaration);

    // A declaration without a rate modifier has a category whatever its keyword is, so
    // this declaration, which has no category, has a rate modifier.
    //
    const CSTRateModifier* rateModifier = category.rateModifier;
    SLANG_ASSERT(category.contentClass == DeclContentClass::ErrorVar);
    SLANG_ASSERT(rateModifier);

    // The parser has reported a rate modifier that lacks its name, and we have nothing
    // to add about a rate that the source text does not name.
    //
    if (rateModifier->name == kNoToken)
        return;

    // Either the language has no rate of that name, or it has one that no declaration
    // with this keyword can have.
    //
    const String rateText = getTextOfTokens(tree, rateModifier);
    const SourceRange modifierRange = getRangeOfNode(tree, rateModifier);
    if (!category.rateInfo)
    {
        m_sink->diagnose(Diagnostics::UnknownRate{.rate = rateText, .modifier = modifierRange});
        return;
    }
    const TokenIndex keyword = getFirstTokenAfterModifiers(declaration);
    m_sink->diagnose(Diagnostics::RateNotAllowedWithKeyword{
        .keyword = String(getSpellingOrEmpty(tree, keyword)),
        .rate = rateText,
        .modifier = modifierRange});
}

/// Report each modifier of `modifiers` whose class is not in `allowedModifiers`, and
/// each modifier that an earlier modifier of the list excludes.
///
/// Returns the set of the classes of the modifiers of the list that are of an allowed
/// class. `modifiers` is the list of the modifiers of one declaration of `tree`.
///
ModifierClassSet DeclarationValidator::validateModifiers(
    const SyntaxTree& tree,
    CSTList<CSTModifier> modifiers,
    ModifierClassSet allowedModifiers)
{
    ModifierClassSet carriedModifiers = 0;
    for (Index i = 0; i < modifiers.getCount(); i++)
    {
        // What an attribute means is up to its declaration, which we cannot look up
        // yet, so we pass over every attribute.
        //
        const CSTModifier* modifier = modifiers[i];
        if (is<CSTAttribute>(modifier))
            continue;

        // A modifier of a class that is not allowed takes no further part: it neither
        // counts as carried, nor excludes a later modifier.
        //
        const ModifierClassSet classOfModifier = getSetOfModifierClass(modifier->nodeClass);
        if ((allowedModifiers & classOfModifier) == 0)
        {
            m_sink->diagnose(Diagnostics::ModifierNotAllowed{
                .modifier = getRangeOfNode(tree, modifier),
                .modifierText = getTextOfTokens(tree, modifier)});
            continue;
        }

        // Among the allowed modifiers, each pair must be able to stand together. We
        // report a modifier once, against the first earlier modifier that excludes it.
        //
        for (Index j = 0; j < i; j++)
        {
            const CSTModifier* earlierModifier = modifiers[j];
            const bool isEarlierModifierAllowed =
                (allowedModifiers & getSetOfModifierClass(earlierModifier->nodeClass)) != 0;
            if (!isEarlierModifierAllowed)
                continue;
            if (!doModifierClassesExcludeEachOther(earlierModifier->nodeClass, modifier->nodeClass))
                continue;

            m_sink->diagnose(Diagnostics::DuplicateModifier{
                .existingModifier = getTextOfTokens(tree, earlierModifier),
                .modifier = getRangeOfNode(tree, modifier),
                .modifierText = getTextOfTokens(tree, modifier)});
            break;
        }
        carriedModifiers |= classOfModifier;
    }
    return carriedModifiers;
}

/// Report each rate modifier of `modifiers`, the modifiers of a parameter declaration
/// of `tree`, whose rate is not one that a parameter of an entry point can have.
///
/// `allowedModifiers` is the set of the modifier classes that the parameter may carry.
/// The function reports nothing when the set does not hold the class of rate modifiers,
/// because `validateModifiers` has then reported each rate modifier already.
///
void DeclarationValidator::validateRatesOfParameter(
    const SyntaxTree& tree,
    CSTList<CSTModifier> modifiers,
    ModifierClassSet allowedModifiers)
{
    if ((allowedModifiers & getSetOfModifierClass(CSTNodeClass::RateModifier)) == 0)
        return;

    for (Index i = 0; i < modifiers.getCount(); i++)
    {
        // Only a rate modifier states a rate.
        //
        const CSTRateModifier* rateModifier = as<CSTRateModifier>(modifiers[i]);
        if (!rateModifier)
            continue;

        // The parser has reported a rate modifier that lacks its name.
        //
        if (rateModifier->name == kNoToken)
            continue;

        const RateInfo* rateInfo = findRateInfo(getSpellingOrEmpty(tree, rateModifier->name));
        if (!rateInfo)
        {
            m_sink->diagnose(Diagnostics::UnknownRate{
                .rate = getTextOfTokens(tree, rateModifier),
                .modifier = getRangeOfNode(tree, rateModifier)});
            continue;
        }
        if (rateInfo->isRateOfEntryPointParameter)
            continue;

        m_sink->diagnose(Diagnostics::ModifierNotAllowed{
            .modifier = getRangeOfNode(tree, rateModifier),
            .modifierText = getTextOfTokens(tree, rateModifier)});
    }
}

} // namespace

void validateDeclarations(
    ConstArrayView<const SyntaxTree*> trees,
    const DeclBinding* moduleBinding,
    DiagnosticSink* sink)
{
    DeclarationValidator validator(sink);
    for (const SyntaxTree* tree : trees)
        validator.validateHeadDeclarations(*tree);
    validator.validateScopesOfContent(moduleBinding->content);
}

} // namespace SlangRemastered
