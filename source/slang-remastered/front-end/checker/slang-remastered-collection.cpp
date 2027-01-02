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
// The walk also creates six kinds of binding for a node that is no declaration,
// because a reference has to be able to name what each stands for:
//
// - A conformance, for the term of each base of a nominal type declaration, which is a
//   struct or an enum, and of each base of an extension
// - A conformance requirement, for the term of each base of an interface
// - A conformance requirement, for the term of each base of an associated type of an
//   interface
// - The witness parameter of a constraint, for the clause in which a generic type
//   parameter states the constraint after its name, and for each `where` clause that
//   states a conformance proposition
// - The conforming type of an interface, for the body of the interface
// - The self witness parameter of an interface, for the body of the interface as well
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

    /// The bindings gathered so far, in the order in which the scope will hold them.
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
    DeclContent* addDeclarationWithSignature(
        ScopeBuilder& scope,
        const CSTNode* syntaxNode,
        TokenIndex nameToken,
        DeclContentClass contentClass,
        const CSTFunctionSignature* signature);

    //
    // The walk over the syntax tree
    //

    void collectDeclarationInto(const CSTDeclaration* declaration, ScopeBuilder& scope);
    void collectDeclarationsInto(CSTList<CSTDeclaration> declarations, ScopeBuilder& scope);
    void collectConformanceRequirementsOfAssociatedType(
        const CSTAssociatedTypeDeclaration* declaration,
        ScopeBuilder& scope);
    void collectConformancesOfBases(const CSTBasesClause* bases, ScopeBuilder& scope);
    void collectGenericParameter(const CSTGenericParameter* parameter, ScopeBuilder& scope);
    void collectWitnessParameter(const CSTGenericParameter* parameter, ScopeBuilder& scope);
    void collectWitnessParametersOfWhereClauses(const CSTNode* declaration, ScopeBuilder& scope);
    const Scope* collectParameters(const DeclContent* owner, const CSTParametersClause* clause);
    const Scope* collectMembersOfExtension(
        const DeclContent* owner,
        const CSTExtensionDeclaration* declaration);
    const Scope* collectMembersOfStruct(
        const DeclContent* owner,
        const CSTStructDeclaration* declaration);
    const Scope* collectMembersOfInterface(
        const DeclContent* owner,
        const CSTInterfaceDeclaration* declaration);
    const Scope* collectImplicitParamsOfInterface(
        const DeclContent* owner,
        const CSTInterfaceDeclaration* declaration);
    const Scope* collectMembersOfEnum(
        const DeclContent* owner,
        const CSTEnumDeclaration* declaration);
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

/// Begin a scope of the content `owner`, with the parent `parent`.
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
    // We copy the list of the bindings into the memory arena, where it lives as long as
    // the scope does. A scope without bindings needs no memory for the list.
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

/// Get the scope that directly surrounds the scopes of `leafContent`: the parameter
/// scope of the generic content that wraps `leafContent` when there is one, and
/// otherwise the scope that holds the binding.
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
        SLANG_ASSERT(tree);
        SLANG_ASSERT(tree->root);
        m_tree = tree;
        collectDeclarationsInto(tree->root->declarations, memberScope);
    }

    // A name that the module does not declare can be declared by a module that it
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

/// Set the fields of `binding`, the binding of a module, that come from the source
/// text: `tree`, `syntaxNode`, `nameToken` and `name`.
///
void DeclarationCollector::setOriginOfModule(
    DeclBinding* binding,
    ConstArrayView<const SyntaxTree*> trees)
{
    // The name of a module comes from a module declaration. Nothing reports a module
    // whose source units hold more than one such declaration yet, and the first one
    // that we find is the origin of the binding.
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
/// return the leaf content of the binding. `syntaxNode` is a declaration node, or the
/// node that a conformance, a conformance requirement, a witness parameter or a
/// conforming type came from.
///
/// `nameToken` is the token that gives the declaration its name, or `kNoToken`.
/// `contentClass` is the class of the leaf content. When `genericParameters` is not
/// null, the content of the binding is a generic content that wraps the leaf content,
/// with a parameter scope that holds the parameters of the clause, and after them the
/// witness parameter of each constraint that the declaration states: first those of
/// the constraints that the type parameters of the clause state after their names,
/// and then those of the `where` clauses of `syntaxNode`.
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

    // The parser gives a declaration whose name the source text lacks no name token,
    // so the binding has a name token exactly when its name is not empty, as it
    // promises.
    //
    SLANG_ASSERT((nameToken == kNoToken) == (binding->name.getLength() == 0));
    binding->nameToken = nameToken;

    DeclContent* leafContent = create<DeclContent>();
    leafContent->contentClass = contentClass;
    leafContent->binding = binding;
    binding->content = leafContent;

    // A generic parameters clause puts a generic content between the binding and the
    // leaf content. We create its parameter scope here, before the caller creates any
    // scope of the leaf content, because the parameter scope of the generic content
    // surrounds them.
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

        // A constraint has a generic parameter of its own, its witness parameter,
        // whether a type parameter states the constraint after its name or a `where`
        // clause states it. The witness parameters stand after the declared
        // parameters, so that the position of a declared parameter in the scope is its
        // position in the clause. Those of the type parameters stand first, in the
        // order of the type parameters, and those of the `where` clauses after them,
        // in the order of the clauses.
        //
        for (Index i = 0; i < parameters.getCount(); i++)
            collectWitnessParameter(parameters[i], parameterScope);
        collectWitnessParametersOfWhereClauses(syntaxNode, parameterScope);
        genericContent->parameterScope = finishScope(parameterScope);
    }

    scope.bindings.add(binding);
    return leafContent;
}

/// Add to `scope` the binding of a declaration that has a function signature, as
/// `addDeclaration` does, and give its leaf content the parameter scope that holds the
/// parameters of `signature`.
///
DeclContent* DeclarationCollector::addDeclarationWithSignature(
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
void DeclarationCollector::collectDeclarationsInto(
    CSTList<CSTDeclaration> declarations,
    ScopeBuilder& scope)
{
    for (Index i = 0; i < declarations.getCount(); i++)
        collectDeclarationInto(declarations[i], scope);
}

/// Add to `scope` the binding of `declaration`, when the declaration has one, with the
/// scopes of its content and the bindings of the declarations inside it.
///
void DeclarationCollector::collectDeclarationInto(
    const CSTDeclaration* declaration,
    ScopeBuilder& scope)
{
    // A declaration of the head of a source unit adds no declaration to the module.
    //
    if (isHeadDeclaration(declaration->nodeClass))
        return;

    // The class of the node decides the class of the content, and which scopes the
    // content has, with two exceptions. The class of the content of a variable
    // declaration or of a program parameter declaration also depends on its keyword
    // and on its rate modifier, and that of an accessor declaration on its keyword.
    //
    switch (declaration->nodeClass)
    {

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
            addDeclarationWithSignature(
                scope,
                node,
                node->name,
                DeclContentClass::Func,
                node->signature);
            return;
        }

    case CSTNodeClass::EntryPointDeclaration:
        {
            auto node = static_cast<const CSTEntryPointDeclaration*>(declaration);
            addDeclarationWithSignature(
                scope,
                node,
                node->name,
                DeclContentClass::EntryPoint,
                node->signature);
            return;
        }

    // A constructor has no name of its own: code refers to it through the type that it
    // is a member of.
    //
    case CSTNodeClass::ConstructorDeclaration:
        {
            auto node = static_cast<const CSTConstructorDeclaration*>(declaration);
            addDeclarationWithSignature(
                scope,
                node,
                kNoToken,
                DeclContentClass::Constructor,
                node->signature);
            return;
        }

    // A subscript has no name of its own either. Its accessors can name its parameters,
    // so the scope of the accessors lies inside the parameter scope.
    //
    case CSTNodeClass::SubscriptDeclaration:
        {
            auto node = static_cast<const CSTSubscriptDeclaration*>(declaration);
            DeclContent* content = addDeclarationWithSignature(
                scope,
                node,
                kNoToken,
                DeclContentClass::Subscript,
                node->signature);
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
            const VariableClassification category = classifyVariable(*m_tree, node);
            addDeclaration(scope, node, node->name, category.contentClass);
            return;
        }

    case CSTNodeClass::ProgramParameterDeclaration:
        {
            auto node = static_cast<const CSTProgramParameterDeclaration*>(declaration);
            const VariableClassification category = classifyVariable(*m_tree, node);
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
            content->memberScope = collectMembersOfStruct(content, node);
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
            content->parameterScope = collectImplicitParamsOfInterface(content, node);
            content->memberScope = collectMembersOfInterface(content, node);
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
            content->memberScope = collectMembersOfEnum(content, node);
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

    // An extension has no name: it makes the type that it extends conform to
    // interfaces, and its members are there to satisfy them.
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
            content->memberScope = collectMembersOfExtension(content, node);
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
            collectConformanceRequirementsOfAssociatedType(node, scope);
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

/// Add to `scope`, when it is the member scope of an interface, the binding of a
/// conformance requirement for each base of the associated type `declaration`, whose
/// own binding `scope` already holds. Adds nothing to any other scope.
///
void DeclarationCollector::collectConformanceRequirementsOfAssociatedType(
    const CSTAssociatedTypeDeclaration* declaration,
    ScopeBuilder& scope)
{
    if (!declaration->bases)
        return;

    // Validation reports an associated type that is declared outside an interface,
    // and a binding for a base of such a declaration would get a report of its own
    // for the same mistake.
    //
    if (scope.scope->owner->contentClass != DeclContentClass::Interface)
        return;

    // A base of an associated type states that the type which satisfies the
    // associated type conforms to the interface of the base. A nominal type that
    // conforms to the interface of the associated type has to provide a witness of
    // that, as it provides something for every other requirement. Each base is
    // therefore a requirement of its own, without a name. The syntax node of its
    // binding is the term of the base, as the term of a base of a nominal type
    // declaration or of an extension is the syntax node of the binding of a
    // conformance.
    //
    const auto& bases = declaration->bases->bases;
    for (Index i = 0; i < bases.getCount(); i++)
        addDeclaration(scope, bases[i], kNoToken, DeclContentClass::ConformanceRequirement);
}

/// Add to `scope` the binding of the generic parameter `parameter`.
///
void DeclarationCollector::collectGenericParameter(
    const CSTGenericParameter* parameter,
    ScopeBuilder& scope)
{
    // Each class of generic parameter has a content class of its own. Every generic
    // parameter that the clause declares has a name, and none holds a scope.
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

/// Add to `scope` the binding of a witness parameter for the constraint of the generic
/// parameter `parameter`, when `parameter` is a type parameter that states one.
///
void DeclarationCollector::collectWitnessParameter(
    const CSTGenericParameter* parameter,
    ScopeBuilder& scope)
{
    // A type parameter states a constraint as a type after its name, as in `T : I`:
    // an argument for `T` must conform to `I`. A use of the generic declaration then
    // passes, with the type, a witness that the type conforms, and the witness
    // parameter of the constraint is the parameter that takes the witness. The
    // parameter has no name, and its node is the clause that states the constraint.
    //
    auto typeParameter = as<CSTGenericTypeParameter>(parameter);
    if (!typeParameter)
        return;
    if (!typeParameter->typeAscription)
        return;
    addDeclaration(scope, typeParameter->typeAscription, kNoToken, DeclContentClass::WitnessParam);
}

/// Add to `scope` the binding of a witness parameter for each `where` clause of
/// `declaration`, the node of a declaration with a generic parameters clause, that
/// states a conformance proposition.
///
void DeclarationCollector::collectWitnessParametersOfWhereClauses(
    const CSTNode* declaration,
    ScopeBuilder& scope)
{
    // A `where` clause with a conformance proposition states a constraint as a type
    // parameter does after its name: `where T.A : I` asks that the associated type
    // `A` of an argument for `T` conform to `I`. The constraint has a witness
    // parameter of its own, whose node is the clause. A `where` clause with any other
    // proposition gets no binding, and neither does a `where` clause of a declaration
    // without a generic parameters clause, which has no generic content to hold a
    // witness parameter.
    //
    const CSTList<CSTRequirementClause> clauses = getRequirementClausesOfDeclaration(declaration);
    for (Index i = 0; i < clauses.getCount(); i++)
    {
        if (!doesClauseStateConformanceProposition(clauses[i]))
            continue;
        addDeclaration(scope, clauses[i], kNoToken, DeclContentClass::WitnessParam);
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
            collectDeclarationInto(parameters[i], scope);
    }
    return finishScope(scope);
}

/// Create the member scope of `owner`, the leaf content of the extension declaration
/// `declaration`, with the binding of a conformance for each base of the bases clause,
/// and then the binding of each declaration of the body.
///
const Scope* DeclarationCollector::collectMembersOfExtension(
    const DeclContent* owner,
    const CSTExtensionDeclaration* declaration)
{
    ScopeBuilder scope = beginScope(getScopeAroundContent(owner), owner);
    collectConformancesOfBases(declaration->bases, scope);
    collectDeclarationsInto(declaration->body->declarations, scope);
    return finishScope(scope);
}

/// Add to `scope`, the member scope of a nominal type declaration or of an extension,
/// the binding of a conformance for each base of `bases`, the bases clause of the
/// declaration.
///
/// `bases` is null for a declaration without a bases clause, and the function then
/// adds nothing.
///
void DeclarationCollector::collectConformancesOfBases(
    const CSTBasesClause* bases,
    ScopeBuilder& scope)
{
    // A base of a nominal type declaration states that the type conforms to an
    // interface, and a base of an extension states that the type which the extension
    // extends does. Each base is a declaration of its own, without a name, whose syntax
    // node is the term of the base, so that the checker can speak of one conformance
    // apart from the others.
    //
    // The bases clause of an enum can also name the tag type of the enum, and the
    // syntax of a base does not say which of the two it names. The base that names
    // the tag type therefore gets a binding here as well, and the checker, which
    // evaluates the term, is what tells it from a conformance.
    //
    if (!bases)
        return;
    const auto& terms = bases->bases;
    for (Index i = 0; i < terms.getCount(); i++)
        addDeclaration(scope, terms[i], kNoToken, DeclContentClass::Conformance);
}

/// Create the member scope of `owner`, the leaf content of the struct declaration
/// `declaration`, with the binding of a conformance for each base of the bases clause,
/// and then the binding of each declaration of the body.
///
const Scope* DeclarationCollector::collectMembersOfStruct(
    const DeclContent* owner,
    const CSTStructDeclaration* declaration)
{
    ScopeBuilder scope = beginScope(getScopeAroundContent(owner), owner);
    collectConformancesOfBases(declaration->bases, scope);
    collectDeclarationsInto(declaration->body->declarations, scope);
    return finishScope(scope);
}

/// Create the member scope of `owner`, the leaf content of the interface declaration
/// `declaration`, with the binding of a conformance requirement for each base of the
/// bases clause, and then the binding of each declaration of the body.
///
const Scope* DeclarationCollector::collectMembersOfInterface(
    const DeclContent* owner,
    const CSTInterfaceDeclaration* declaration)
{
    ScopeBuilder scope = beginScope(getScopeAroundContent(owner), owner);

    // A base of an interface states that a type which conforms to the interface
    // conforms to the interface of the base as well. A nominal type that conforms to
    // the interface has to provide a witness of that, as it provides something for
    // every other requirement, so each base is a requirement of its own, without a
    // name, whose syntax node is the term of the base. These conformance requirements
    // stand before the members, which is how
    // `isConformanceRequirementOfBaseOfInterface` tells them from the conformance
    // requirements of an associated type.
    //
    if (declaration->bases)
    {
        const auto& bases = declaration->bases->bases;
        for (Index i = 0; i < bases.getCount(); i++)
            addDeclaration(scope, bases[i], kNoToken, DeclContentClass::ConformanceRequirement);
    }
    collectDeclarationsInto(declaration->body->declarations, scope);
    return finishScope(scope);
}

/// Create the parameter scope of `owner`, the leaf content of the interface declaration
/// `declaration`, with the bindings of the conforming type and of the self witness
/// parameter of the interface.
///
const Scope* DeclarationCollector::collectImplicitParamsOfInterface(
    const DeclContent* owner,
    const CSTInterfaceDeclaration* declaration)
{
    // An interface has a parameter that the source text does not write: the type
    // that conforms to the interface. The declarations of the interface speak of that
    // type, as a function that is called on an instance does of the type of its
    // instance, so the type needs a binding. The binding has no name, so no lookup
    // finds it. No node of the syntax tree declares the type, so we give the binding
    // the body of the interface, whose declarations speak of the type, as its node.
    //
    ScopeBuilder scope = beginScope(getScopeAroundContent(owner), owner);
    addDeclaration(scope, declaration->body, kNoToken, DeclContentClass::ConformingTypeParam);

    // What the name of a requirement denotes depends on the conforming type, so in a
    // declaration of the interface the name stands for the requirement through a
    // witness that the conforming type conforms to the interface. The interface
    // takes that witness as a second parameter that the source text does not write,
    // the self witness parameter, whose binding gets the body of the interface as
    // its node as well.
    //
    addDeclaration(scope, declaration->body, kNoToken, DeclContentClass::WitnessParam);
    return finishScope(scope);
}

/// Create the member scope of `owner`, the leaf content of the enum declaration
/// `declaration`, with the binding of a conformance for each base of the bases clause,
/// and then the binding of each declaration of the body.
///
const Scope* DeclarationCollector::collectMembersOfEnum(
    const DeclContent* owner,
    const CSTEnumDeclaration* declaration)
{
    ScopeBuilder scope = beginScope(getScopeAroundContent(owner), owner);
    collectConformancesOfBases(declaration->bases, scope);

    // The body of an enum declaration has one of two forms: a list of cases, or a
    // declaration body. A well-formed node holds exactly one of the two, and a node
    // with a syntax error can hold neither.
    //
    if (declaration->caseListBody)
    {
        const CSTSeparatedList<CSTEnumCase> cases = declaration->caseListBody->cases;
        for (Index i = 0; i < cases.getCount(); i++)
            collectDeclarationInto(cases[i], scope);
    }
    if (declaration->declarationBody)
        collectDeclarationsInto(declaration->declarationBody->declarations, scope);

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
        collectDeclarationInto(accessors[i], scope);
    return finishScope(scope);
}

} // namespace

bool isHeadDeclaration(CSTNodeClass nodeClass)
{
    switch (nodeClass)
    {
    case CSTNodeClass::ModuleDeclaration:
    case CSTNodeClass::ImplementingDeclaration:
    case CSTNodeClass::IncludeDeclaration:
    case CSTNodeClass::ImportDeclaration:
        return true;
    default:
        return false;
    }
}

VariableClassification classifyVariable(const SyntaxTree& tree, const CSTDeclaration* declaration)
{
    VariableClassification category;

    const CSTList<CSTModifier> modifiers = declaration->modifiers;
    for (Index i = 0; i < modifiers.getCount(); i++)
    {
        // The first rate modifier of the declaration is the one that counts, so the
        // search ends at it. A declaration with a second one is ill-formed, whatever
        // its category.
        //
        category.rateModifier = as<CSTRateModifier>(modifiers[i]);
        if (category.rateModifier)
            break;
    }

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
    DeclContentClass contentClass = DeclContentClass::Count;
    if (const CSTVariableDeclaration* variable = as<CSTVariableDeclaration>(declaration))
    {
        const UnownedStringSlice keyword = getSpellingOrEmpty(tree, variable->variableKeyword);
        if (keyword == UnownedStringSlice("let"))
        {
            contentClass = classesByKeyword->classOfLet;
        }
        else
        {
            SLANG_ASSERT(keyword == UnownedStringSlice("var"));
            contentClass = classesByKeyword->classOfVar;
        }
    }
    else
    {
        SLANG_ASSERT(is<CSTProgramParameterDeclaration>(declaration));
        contentClass = classesByKeyword->classOfParam;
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
