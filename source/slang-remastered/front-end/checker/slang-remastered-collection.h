// slang-remastered-collection.h
#pragma once

///
/// This file declares the collection of the declarations of a module: the step of
/// checking that creates the scopes, bindings and contents of a module from the syntax
/// trees of its source units. `checker.md` describes the step, and `../hir/hir.md`
/// describes what it creates.
///

#include "slang-remastered/front-end/hir/slang-remastered-decls.h"

namespace SlangRemastered
{

/// The category of a variable declaration, as the keyword and the rate modifier of the
/// declaration state it.
///
struct VariableCategory
{
    /// The content class of the declaration.
    ///
    /// It is `DeclContentClass::ErrorVar` when the keyword and the rate modifier state no
    /// category: the language has no rate with the name of the modifier, or no
    /// declaration with that keyword has that rate.
    ///
    DeclContentClass contentClass = DeclContentClass::ErrorVar;

    /// The rate modifier that states the category, which is the first rate modifier of
    /// the declaration. It is null for a declaration without a rate modifier.
    ///
    const CSTRateModifier* rateModifier = nullptr;

    /// What the schema states about the rate of `rateModifier`. It is null when
    /// `rateModifier` is null, and when the language has no rate with the name of the
    /// modifier.
    ///
    const RateInfo* rateInfo = nullptr;
};

/// Get the category of the variable declaration `declaration`, which is a node of
/// `tree`.
///
/// `declaration` must be a `VariableDeclaration` or a `ProgramParameterDeclaration`.
///
VariableCategory getVariableCategory(const SyntaxTree& tree, const CSTDeclaration* declaration);

/// Collect the declarations of a module from the syntax trees of its source units.
///
/// Returns the binding of the module, whose content holds the member scope of the
/// module. Each declaration of `trees` has a binding beneath that scope, apart from the
/// declarations of the head of a source unit (`module`, `implementing`, `include` and
/// `import`) and the erroneous declarations.
///
/// The collection judges no declaration: it creates a binding for a declaration that
/// stands where the language does not allow it, and reports no diagnostic.
///
/// `importedModules` holds the binding of each module that the module imports, and the
/// member scope of the module imports the member scope of each of them.
///
/// `trees` must hold at least one tree, and each tree must have a root. The function
/// allocates the scopes, bindings and contents from `arena`, and they refer to the nodes
/// and to the tokens of `trees` and to the imported modules, so the result is valid only
/// while `arena`, the trees, their token lists, and the imported modules exist.
///
const DeclBinding* collectDeclarations(
    ConstArrayView<const SyntaxTree*> trees,
    ConstArrayView<const DeclBinding*> importedModules,
    MemoryArena& arena);

} // namespace SlangRemastered
