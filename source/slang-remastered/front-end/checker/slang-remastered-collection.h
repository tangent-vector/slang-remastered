// slang-remastered-collection.h
#pragma once

///
/// This file declares the collection of the declarations of a module: the step of
/// checking that creates the scopes, bindings and contents of a module from the syntax
/// trees of its source units. `checker.md` describes the step, and `../hir/hir.md`
/// describes what it creates.
///
/// The file also declares two questions about a declaration node that the collection
/// answers and that other steps of the checker ask: `classifyVariable`, which says what
/// category a variable declaration has, and `isHeadDeclaration`.
///

#include "slang-remastered/front-end/hir/slang-remastered-decls.h"

namespace SlangRemastered
{

/// What the classification of a variable declaration finds: the category that the
/// keyword and the rate modifier of the declaration state, and the rate modifier and
/// the rate that the classification read.
///
struct VariableClassification
{
    /// The content class of the declaration, which is the class of its category.
    ///
    /// It is `DeclContentClass::ErrorVar` when the keyword and the rate modifier state no
    /// category: the rate modifier has no name, the language has no rate with the name
    /// of the modifier, or no declaration with that keyword has that rate.
    ///
    DeclContentClass contentClass = DeclContentClass::ErrorVar;

    /// The first rate modifier of the declaration, which is the one that the
    /// classification reads. It is null for a declaration without a rate modifier.
    ///
    const CSTRateModifier* rateModifier = nullptr;

    /// What the table of rates of `../hir/slang-remastered-decl-defs.lua` states about
    /// the rate of `rateModifier`. It is null when `rateModifier` is null, and when the
    /// language has no rate with the name of the modifier.
    ///
    const RateInfo* rateInfo = nullptr;
};

/// Classify the variable declaration `declaration`, which is a node of `tree`.
///
/// `declaration` must be a `VariableDeclaration` or a `ProgramParameterDeclaration`.
///
VariableClassification classifyVariable(const SyntaxTree& tree, const CSTDeclaration* declaration);

/// Is `nodeClass` the class of a declaration of the head of a source unit: a `module`,
/// an `implementing`, an `include` or an `import` declaration?
///
/// Such a declaration says what the module is, or which other modules it uses, and
/// adds no declaration to the module.
///
bool isHeadDeclaration(CSTNodeClass nodeClass);

/// Collect the declarations of a module from the syntax trees of its source units.
///
/// Returns the binding of the module, whose content holds the member scope of the
/// module. Each declaration of `trees` has a binding beneath that scope, apart from the
/// declarations of the head of a source unit (`module`, `implementing`, `include` and
/// `import`), the erroneous declarations, and the accessor declarations that lack their
/// keyword.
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
