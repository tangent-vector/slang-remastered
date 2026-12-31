// slang-remastered-collection.cpp
#include "slang-remastered/front-end/checker/slang-remastered-collection.h"

//
// # Collection of Declarations
//
// This file implements the collection of the declarations of a module, which
// `checker.md` describes.
//
// The collection is one walk over the declarations of each syntax tree. For each
// declaration node, the walk creates a binding and its content, and then walks the
// declarations that the node holds: its generic parameters, its parameters, its members
// and its accessors. Each of those groups goes into a scope of the content.
//
// Nothing changes a scope, a binding or a content after the collection, but the three
// refer to one another in cycles: a binding names its scope and its content, a content
// names its binding and its scopes, and a scope names its owner and its bindings. The
// walk therefore creates each of them before it knows everything that it holds, and
// fills it in on the way. A `ScopeBuilder` gathers the bindings of a scope for as long
// as the walk is inside that scope.
//

namespace SlangRemastered
{

namespace
{

/// A scope whose bindings the collection is still gathering.
///
struct ScopeBuilder
{
    /// The scope, which holds no bindings until `DeclarationCollector::finishScope`
    /// gives it the gathered ones.
    ///
    Scope* scope = nullptr;

    /// The bindings gathered so far, in the order of their declarations.
    ///
    List<const DeclBinding*> bindings;
};

/// The walk that collects the declarations of one module.
///
class DeclarationCollector
{
public:
    explicit DeclarationCollector(MemoryArena& arena)
        : m_arena(arena)
    {
    }

    /// Collect the declarations of the module whose source units have the syntax trees
    /// `trees`, and return the binding of the module.
    ///
    const DeclBinding* collectModule(
        ConstArrayView<const SyntaxTree*> trees,
        ConstArrayView<const DeclBinding*> importedModules);

private:
    //
    // Scopes
    //

    ScopeBuilder beginScope(const Scope* parent, const DeclContent* owner);
    const Scope* finishScope(ScopeBuilder& builder);
    const Scope* getScopeAroundContent(const DeclContent* leafContent) const;

    //
    // Bindings and contents
    //

    void setOriginOfModule(DeclBinding* binding, ConstArrayView<const SyntaxTree*> trees);
    DeclContent* addDeclaration(
        ScopeBuilder& scope,
        const CSTNode* syntaxNode,
        TokenIndex nameToken,
        DeclContentClass contentClass,
        const CSTGenericParametersClause* genericParameters = nullptr);
    DeclContent* addCallable(
        ScopeBuilder& scope,
        const CSTNode* syntaxNode,
        TokenIndex nameToken,
        DeclContentClass contentClass,
        const CSTFunctionSignature* signature);

    //
    // The walk over the syntax tree
    //

    void collectDeclaration(const CSTDeclaration* declaration, ScopeBuilder& scope);
    void collectDeclarations(CSTList<CSTDeclaration> declarations, ScopeBuilder& scope);
    void collectGenericParameter(const CSTGenericParameter* parameter, ScopeBuilder& scope);
    const Scope* collectParameters(const DeclContent* owner, const CSTParametersClause* clause);
    const Scope* collectMembers(const DeclContent* owner, const CSTDeclarationBody* body);
    const Scope* collectCases(const DeclContent* owner, const CSTEnumDeclaration* declaration);
    const Scope* collectAccessors(
        const DeclContent* owner,
        const Scope* parent,
        const CSTAccessorBody* body);

    /// Create an object of the type `T` in the memory arena, with every member at its
    /// default.
    ///
    template<typename T>
    T* create()
    {
        return new (m_arena.allocateAligned(sizeof(T), alignof(T))) T();
    }

    /// The memory arena that holds the scopes, the bindings and the contents.
    ///
    MemoryArena& m_arena;

    /// The syntax tree of the source unit that the walk is in.
    ///
    const SyntaxTree* m_tree = nullptr;
};

//
// ## Scopes
//

/// Begin a scope with the parent `parent`, which the content `owner` holds.
///
ScopeBuilder DeclarationCollector::beginScope(const Scope* parent, const DeclContent* owner)
{
    ScopeBuilder builder;
    builder.scope = create<Scope>();
    builder.scope->parent = parent;
    builder.scope->owner = owner;
    return builder;
}

/// Give the scope of `builder` the bindings that `builder` gathered, and return the
/// scope.
///
const Scope* DeclarationCollector::finishScope(ScopeBuilder& builder)
{
    // The bindings move into the memory arena, where they live as long as the scope
    // does. A scope without bindings needs no memory for them.
    //
    const Index bindingCount = builder.bindings.getCount();
    if (bindingCount != 0)
    {
        builder.scope->bindings = makeConstArrayView(
            m_arena.allocateAndCopyArray(builder.bindings.getBuffer(), size_t(bindingCount)),
            bindingCount);
    }

    // A lookup finds the bindings with one name by a binary search, so the scope also
    // holds its named bindings in the order of their names. The sort is stable, which
    // keeps the bindings with one name in the order of their declarations.
    //
    List<const DeclBinding*> namedBindings;
    for (const DeclBinding* binding : builder.bindings)
    {
        if (binding->name.getLength() != 0)
            namedBindings.add(binding);
    }
    namedBindings.stableSort([](const DeclBinding* first, const DeclBinding* second)
                             { return compare(first->name, second->name) < 0; });
    const Index namedBindingCount = namedBindings.getCount();
    if (namedBindingCount != 0)
    {
        builder.scope->bindingsByName = makeConstArrayView(
            m_arena.allocateAndCopyArray(namedBindings.getBuffer(), size_t(namedBindingCount)),
            namedBindingCount);
    }
    return builder.scope;
}

/// Get the scope that directly surrounds the scopes of `leafContent`, which is the
/// parent of each scope that nothing else of the content surrounds.
///
/// `leafContent` must be the leaf content of its binding, and the generic content that
/// wraps it, if any, must already have its parameter scope.
///
const Scope* DeclarationCollector::getScopeAroundContent(const DeclContent* leafContent) const
{
    // The parts of a generic declaration can name its generic parameters, so the scope
    // of those parameters surrounds everything else of the declaration.
    //
    const DeclBinding* binding = leafContent->binding;
    if (binding->content != leafContent)
        return binding->content->parameterScope;

    // Every other declaration is directly surrounded by the scope that holds its
    // binding. The binding of a module has no scope, and nothing surrounds a module.
    //
    return binding->scope;
}

//
// ## Bindings and Contents
//

const DeclBinding* DeclarationCollector::collectModule(
    ConstArrayView<const SyntaxTree*> trees,
    ConstArrayView<const DeclBinding*> importedModules)
{
    SLANG_ASSERT(trees.getCount() > 0);

    // A module is a declaration that no scope holds. Its binding and its content are the
    // root of everything else that we create.
    //
    DeclBinding* binding = create<DeclBinding>();
    DeclContent* content = create<DeclContent>();
    content->contentClass = DeclContentClass::Module;
    content->binding = binding;
    binding->content = content;
    setOriginOfModule(binding, trees);

    // The source units of a module share one scope: a declaration of one source unit is
    // visible in every other. We therefore gather the declarations of every tree into
    // the member scope of the module, in the order of the trees.
    //
    ScopeBuilder memberScope = beginScope(nullptr, content);
    for (const SyntaxTree* tree : trees)
    {
        SLANG_ASSERT(tree && tree->root);
        m_tree = tree;
        collectDeclarations(tree->root->declarations, memberScope);
    }

    // A name that the module does not declare can be a name of a module that it
    // imports, so the member scope of the module imports the member scope of each of
    // those modules.
    //
    List<const Scope*> importedScopes;
    for (const DeclBinding* importedModule : importedModules)
    {
        SLANG_ASSERT(importedModule->content->contentClass == DeclContentClass::Module);
        importedScopes.add(importedModule->content->memberScope);
    }
    const Index importedScopeCount = importedScopes.getCount();
    if (importedScopeCount != 0)
    {
        memberScope.scope->importedScopes = makeConstArrayView(
            m_arena.allocateAndCopyArray(importedScopes.getBuffer(), size_t(importedScopeCount)),
            importedScopeCount);
    }
    content->memberScope = finishScope(memberScope);
    return binding;
}

/// Set the members of `binding`, the binding of a module, that say where the module
/// came from: its syntax tree, its syntax node, and its name.
///
void DeclarationCollector::setOriginOfModule(
    DeclBinding* binding,
    ConstArrayView<const SyntaxTree*> trees)
{
    // The name of a module comes from a module declaration, which at most one source
    // unit of a well-formed module has. The first one that we find is the origin of the
    // binding.
    //
    for (const SyntaxTree* tree : trees)
    {
        const CSTList<CSTDeclaration> declarations = tree->root->declarations;
        for (Index i = 0; i < declarations.getCount(); i++)
        {
            const CSTModuleDeclaration* moduleDeclaration =
                as<CSTModuleDeclaration>(declarations[i]);
            if (!moduleDeclaration)
                continue;

            binding->tree = tree;
            binding->syntaxNode = moduleDeclaration;
            binding->nameToken = moduleDeclaration->name;
            binding->name = getSpellingOrEmpty(*tree, moduleDeclaration->name);
            return;
        }
    }

    // A module without a module declaration has no name in its source text. Its binding
    // then stands for the first source unit as a whole.
    //
    binding->tree = trees[0];
    binding->syntaxNode = trees[0]->root;
}

/// Add to `scope` the binding of the declaration that came from `syntaxNode`, and
/// return the leaf content of the binding.
///
/// `nameToken` is the token that gives the declaration its name, or `kNoToken`.
/// `contentClass` is the class of the leaf content. When `genericParameters` is not
/// null, the content of the binding is a generic content that wraps the leaf content,
/// with a parameter scope that holds the parameters of the clause.
///
/// The leaf content that the function returns has no scopes: the caller creates the
/// ones that the class of the content has.
///
DeclContent* DeclarationCollector::addDeclaration(
    ScopeBuilder& scope,
    const CSTNode* syntaxNode,
    TokenIndex nameToken,
    DeclContentClass contentClass,
    const CSTGenericParametersClause* genericParameters)
{
    DeclBinding* binding = create<DeclBinding>();
    binding->scope = scope.scope;
    binding->tree = m_tree;
    binding->syntaxNode = syntaxNode;
    binding->name = getSpellingOrEmpty(*m_tree, nameToken);

    // A declaration whose name the source text lacks has a name token that names
    // nothing, and the binding promises `kNoToken` whenever its name is empty.
    //
    if (binding->name.getLength() != 0)
        binding->nameToken = nameToken;

    DeclContent* leafContent = create<DeclContent>();
    leafContent->contentClass = contentClass;
    leafContent->binding = binding;
    binding->content = leafContent;

    // A generic parameters clause puts a generic content between the binding and the
    // leaf content. We create its parameter scope here, before the caller creates any
    // scope of the leaf content, because that scope surrounds the others.
    //
    if (genericParameters)
    {
        DeclContent* genericContent = create<DeclContent>();
        genericContent->contentClass = DeclContentClass::Generic;
        genericContent->binding = binding;
        genericContent->innerContent = leafContent;
        binding->content = genericContent;

        ScopeBuilder parameterScope = beginScope(scope.scope, genericContent);
        const CSTSeparatedList<CSTGenericParameter> parameters = genericParameters->parameters;
        for (Index i = 0; i < parameters.getCount(); i++)
            collectGenericParameter(parameters[i], parameterScope);
        genericContent->parameterScope = finishScope(parameterScope);
    }

    scope.bindings.add(binding);
    return leafContent;
}

/// Add to `scope` the binding of a declaration that has a function signature, as
/// `addDeclaration` does, and give its leaf content the parameter scope that holds the
/// parameters of `signature`.
///
DeclContent* DeclarationCollector::addCallable(
    ScopeBuilder& scope,
    const CSTNode* syntaxNode,
    TokenIndex nameToken,
    DeclContentClass contentClass,
    const CSTFunctionSignature* signature)
{
    DeclContent* content =
        addDeclaration(scope, syntaxNode, nameToken, contentClass, signature->genericParameters);
    content->parameterScope = collectParameters(content, signature->parameters);
    return content;
}

//
// ## The Walk over the Syntax Tree
//

/// Get the content class of the accessor declaration `accessor`, which is a node of
/// `tree` and has its keyword.
///
DeclContentClass getClassOfAccessor(const SyntaxTree& tree, const CSTAccessorDeclaration* accessor)
{
    const UnownedStringSlice keyword = getSpellingOrEmpty(tree, accessor->accessorKeyword);
    if (keyword == UnownedStringSlice("get"))
        return DeclContentClass::GetAccessor;
    if (keyword == UnownedStringSlice("set"))
        return DeclContentClass::SetAccessor;

    // The schema of the syntax tree gives the keyword of an accessor three spellings.
    //
    SLANG_ASSERT(keyword == UnownedStringSlice("ref"));
    return DeclContentClass::RefAccessor;
}

/// Add to `scope` the binding of each declaration of `declarations` that has one.
///
void DeclarationCollector::collectDeclarations(
    CSTList<CSTDeclaration> declarations,
    ScopeBuilder& scope)
{
    for (Index i = 0; i < declarations.getCount(); i++)
        collectDeclaration(declarations[i], scope);
}

/// Add to `scope` the binding of `declaration`, when the declaration has one, with the
/// scopes of its content and the bindings of the declarations inside it.
///
void DeclarationCollector::collectDeclaration(
    const CSTDeclaration* declaration,
    ScopeBuilder& scope)
{
    // The class of the node decides the class of the content, and which scopes the
    // content has. The one exception is a variable declaration, whose class also
    // depends on its keyword and on its rate modifier.
    //
    switch (declaration->nodeClass)
    {
    // The declarations of the head of a source unit say what the module is, and which
    // other modules it uses. None of them adds a declaration to the module.
    //
    case CSTNodeClass::ModuleDeclaration:
    case CSTNodeClass::ImplementingDeclaration:
    case CSTNodeClass::IncludeDeclaration:
    case CSTNodeClass::ImportDeclaration:
        return;

    // An erroneous declaration is a run of tokens that the parser could not read as a
    // declaration, so we know nothing about it that a binding could hold.
    //
    case CSTNodeClass::ErrorDeclaration:
        return;

    // A function and an entry point each have a name, and a signature whose parameters
    // go into the parameter scope.
    //
    case CSTNodeClass::FunctionDeclaration:
        {
            auto node = static_cast<const CSTFunctionDeclaration*>(declaration);
            addCallable(scope, node, node->name, DeclContentClass::Func, node->signature);
            return;
        }

    case CSTNodeClass::EntryPointDeclaration:
        {
            auto node = static_cast<const CSTEntryPointDeclaration*>(declaration);
            addCallable(scope, node, node->name, DeclContentClass::EntryPoint, node->signature);
            return;
        }

    // A constructor and a subscript have no name of their own: code refers to them
    // through the type that they are members of.
    //
    case CSTNodeClass::ConstructorDeclaration:
        {
            auto node = static_cast<const CSTConstructorDeclaration*>(declaration);
            addCallable(scope, node, kNoToken, DeclContentClass::Constructor, node->signature);
            return;
        }

    // The accessors of a subscript can name its parameters, so the scope of the
    // accessors lies inside the parameter scope.
    //
    case CSTNodeClass::SubscriptDeclaration:
        {
            auto node = static_cast<const CSTSubscriptDeclaration*>(declaration);
            DeclContent* content =
                addCallable(scope, node, kNoToken, DeclContentClass::Subscript, node->signature);
            content->memberScope = collectAccessors(content, content->parameterScope, node->body);
            return;
        }

    // A property has no parameters, so the scope of its accessors lies directly inside
    // the scope around the property.
    //
    case CSTNodeClass::PropertyDeclaration:
        {
            auto node = static_cast<const CSTPropertyDeclaration*>(declaration);
            DeclContent* content =
                addDeclaration(scope, node, node->name, DeclContentClass::Property);
            content->memberScope =
                collectAccessors(content, getScopeAroundContent(content), node->body);
            return;
        }

    // The keyword of an accessor decides its content class, and its parameters clause,
    // when it has one, fills its parameter scope.
    //
    case CSTNodeClass::AccessorDeclaration:
        {
            auto node = static_cast<const CSTAccessorDeclaration*>(declaration);

            // Where the tokens of an accessor body begin no accessor, the parser creates
            // an accessor declaration that lacks its keyword. Such a node is erroneous
            // in the way that an erroneous declaration is, and gets no binding either.
            //
            if (node->accessorKeyword == kNoToken)
                return;

            DeclContent* content =
                addDeclaration(scope, node, kNoToken, getClassOfAccessor(*m_tree, node));
            content->parameterScope = collectParameters(content, node->parameters);
            return;
        }

    // The content class of a variable is its category. A variable holds no scope.
    //
    case CSTNodeClass::VariableDeclaration:
        {
            auto node = static_cast<const CSTVariableDeclaration*>(declaration);
            const VariableCategory category = getVariableCategory(*m_tree, node);
            addDeclaration(scope, node, node->name, category.contentClass);
            return;
        }

    case CSTNodeClass::ProgramParameterDeclaration:
        {
            auto node = static_cast<const CSTProgramParameterDeclaration*>(declaration);
            const VariableCategory category = getVariableCategory(*m_tree, node);
            addDeclaration(scope, node, node->name, category.contentClass);
            return;
        }

    // A struct and an interface each hold their members in a declaration body, and
    // can be generic.
    //
    case CSTNodeClass::StructDeclaration:
        {
            auto node = static_cast<const CSTStructDeclaration*>(declaration);
            DeclContent* content = addDeclaration(
                scope,
                node,
                node->name,
                DeclContentClass::Struct,
                node->genericParameters);
            content->memberScope = collectMembers(content, node->body);
            return;
        }

    case CSTNodeClass::InterfaceDeclaration:
        {
            auto node = static_cast<const CSTInterfaceDeclaration*>(declaration);
            DeclContent* content = addDeclaration(
                scope,
                node,
                node->name,
                DeclContentClass::Interface,
                node->genericParameters);
            content->memberScope = collectMembers(content, node->body);
            return;
        }

    // An enum is like a struct, apart from the two forms that its body can have.
    //
    case CSTNodeClass::EnumDeclaration:
        {
            auto node = static_cast<const CSTEnumDeclaration*>(declaration);
            DeclContent* content = addDeclaration(
                scope,
                node,
                node->name,
                DeclContentClass::Enum,
                node->genericParameters);
            content->memberScope = collectCases(content, node);
            return;
        }

    // The source text writes an enum case in one of two forms, one for each form of the
    // body of an enum declaration. Both declare the same thing.
    //
    case CSTNodeClass::EnumCase:
        {
            auto node = static_cast<const CSTEnumCase*>(declaration);
            addDeclaration(scope, node, node->name, DeclContentClass::EnumCase);
            return;
        }

    case CSTNodeClass::EnumCaseDeclaration:
        {
            auto node = static_cast<const CSTEnumCaseDeclaration*>(declaration);
            addDeclaration(scope, node, node->name, DeclContentClass::EnumCase);
            return;
        }

    // An extension has no name: it adds members to the type that it extends.
    //
    case CSTNodeClass::ExtensionDeclaration:
        {
            auto node = static_cast<const CSTExtensionDeclaration*>(declaration);
            DeclContent* content = addDeclaration(
                scope,
                node,
                kNoToken,
                DeclContentClass::Extension,
                node->genericParameters);
            content->memberScope = collectMembers(content, node->body);
            return;
        }

    // A type alias, an associated type and a parameter each have a name, and hold no
    // scope. Of the three, only a type alias can be generic.
    //
    case CSTNodeClass::TypeAliasDeclaration:
        {
            auto node = static_cast<const CSTTypeAliasDeclaration*>(declaration);
            addDeclaration(
                scope,
                node,
                node->name,
                DeclContentClass::TypeAlias,
                node->genericParameters);
            return;
        }

    case CSTNodeClass::AssociatedTypeDeclaration:
        {
            auto node = static_cast<const CSTAssociatedTypeDeclaration*>(declaration);
            addDeclaration(scope, node, node->name, DeclContentClass::AssociatedType);
            return;
        }

    case CSTNodeClass::ParameterDeclaration:
        {
            auto node = static_cast<const CSTParameterDeclaration*>(declaration);
            addDeclaration(scope, node, node->name, DeclContentClass::Param);
            return;
        }

    default:
        SLANG_UNEXPECTED("a node class that is not a concrete class of declarations");
    }
}

/// Add to `scope` the binding of the generic parameter `parameter`.
///
void DeclarationCollector::collectGenericParameter(
    const CSTGenericParameter* parameter,
    ScopeBuilder& scope)
{
    // Each class of generic parameter has a content class of its own. Every generic
    // parameter has a name, and none holds a scope.
    //
    switch (parameter->nodeClass)
    {
    case CSTNodeClass::GenericTypeParameter:
        {
            auto node = static_cast<const CSTGenericTypeParameter*>(parameter);
            addDeclaration(scope, node, node->name, DeclContentClass::GenericTypeParam);
            return;
        }

    case CSTNodeClass::GenericValueParameter:
        {
            auto node = static_cast<const CSTGenericValueParameter*>(parameter);
            addDeclaration(scope, node, node->name, DeclContentClass::GenericValueParam);
            return;
        }

    case CSTNodeClass::GenericPackParameter:
        {
            auto node = static_cast<const CSTGenericPackParameter*>(parameter);
            addDeclaration(scope, node, node->name, DeclContentClass::GenericPackParam);
            return;
        }

    default:
        SLANG_UNEXPECTED("a node class that is not a concrete class of generic parameters");
    }
}

/// Create the parameter scope of the leaf content `owner`, with the binding of each
/// parameter of `clause`.
///
/// `clause` is null for an accessor that has no parameters clause, and the scope then
/// holds nothing.
///
const Scope* DeclarationCollector::collectParameters(
    const DeclContent* owner,
    const CSTParametersClause* clause)
{
    ScopeBuilder scope = beginScope(getScopeAroundContent(owner), owner);
    if (clause)
    {
        const CSTSeparatedList<CSTParameterDeclaration> parameters = clause->parameters;
        for (Index i = 0; i < parameters.getCount(); i++)
            collectDeclaration(parameters[i], scope);
    }
    return finishScope(scope);
}

/// Create the member scope of the leaf content `owner`, with the binding of each
/// declaration of `body`.
///
const Scope* DeclarationCollector::collectMembers(
    const DeclContent* owner,
    const CSTDeclarationBody* body)
{
    ScopeBuilder scope = beginScope(getScopeAroundContent(owner), owner);
    collectDeclarations(body->declarations, scope);
    return finishScope(scope);
}

/// Create the member scope of `owner`, the leaf content of the enum declaration
/// `declaration`, with the binding of each declaration of the body.
///
const Scope* DeclarationCollector::collectCases(
    const DeclContent* owner,
    const CSTEnumDeclaration* declaration)
{
    ScopeBuilder scope = beginScope(getScopeAroundContent(owner), owner);

    // The body of an enum declaration has one of two forms: a list of cases, or a
    // declaration body. A well-formed node holds exactly one of the two, and a node
    // with a syntax error can hold neither.
    //
    if (declaration->caseListBody)
    {
        const CSTSeparatedList<CSTEnumCase> cases = declaration->caseListBody->cases;
        for (Index i = 0; i < cases.getCount(); i++)
            collectDeclaration(cases[i], scope);
    }
    if (declaration->declarationBody)
        collectDeclarations(declaration->declarationBody->declarations, scope);

    return finishScope(scope);
}

/// Create the member scope of the leaf content `owner`, a property or a subscript, with
/// the parent `parent` and the binding of each accessor of `body`.
///
const Scope* DeclarationCollector::collectAccessors(
    const DeclContent* owner,
    const Scope* parent,
    const CSTAccessorBody* body)
{
    ScopeBuilder scope = beginScope(parent, owner);
    const CSTList<CSTAccessorDeclaration> accessors = body->accessors;
    for (Index i = 0; i < accessors.getCount(); i++)
        collectDeclaration(accessors[i], scope);
    return finishScope(scope);
}

} // namespace

VariableCategory getVariableCategory(const SyntaxTree& tree, const CSTDeclaration* declaration)
{
    VariableCategory category;

    // The first rate modifier of the declaration is the one that counts. A declaration
    // with a second one is ill-formed, whatever its category.
    //
    const CSTList<CSTModifier> modifiers = declaration->modifiers;
    for (Index i = 0; i < modifiers.getCount() && !category.rateModifier; i++)
        category.rateModifier = as<CSTRateModifier>(modifiers[i]);

    // The schema gives the content class for each keyword, both for each rate and for
    // the declarations without a rate modifier. A rate modifier with a name that is not
    // the name of a rate, or without a name, states no category.
    //
    const RateInfo* classesByKeyword = &getInfoOfDeclarationsWithoutRate();
    if (category.rateModifier)
    {
        const UnownedStringSlice rateName = getSpellingOrEmpty(tree, category.rateModifier->name);
        category.rateInfo = findRateInfo(rateName);
        if (!category.rateInfo)
            return category;
        classesByKeyword = category.rateInfo;
    }

    // A program parameter declaration has the keyword `param`, and a variable
    // declaration has `let` or `var`.
    //
    DeclContentClass contentClass = classesByKeyword->classOfParam;
    if (const CSTVariableDeclaration* variable = as<CSTVariableDeclaration>(declaration))
    {
        const UnownedStringSlice keyword = getSpellingOrEmpty(tree, variable->variableKeyword);
        const bool isLet = keyword == UnownedStringSlice("let");
        SLANG_ASSERT(isLet || keyword == UnownedStringSlice("var"));
        contentClass = isLet ? classesByKeyword->classOfLet : classesByKeyword->classOfVar;
    }
    else
    {
        SLANG_ASSERT(is<CSTProgramParameterDeclaration>(declaration));
    }

    // The schema gives `Count` where no declaration with the keyword has the rate, and
    // the category then stays the erroneous one.
    //
    if (contentClass != DeclContentClass::Count)
        category.contentClass = contentClass;
    return category;
}

const DeclBinding* collectDeclarations(
    ConstArrayView<const SyntaxTree*> trees,
    ConstArrayView<const DeclBinding*> importedModules,
    MemoryArena& arena)
{
    DeclarationCollector collector(arena);
    return collector.collectModule(trees, importedModules);
}

} // namespace SlangRemastered
