// slang-remastered-lookup.h
#pragma once

///
/// This file declares the lookup of a name: the step of checking that finds the
/// declarations that a name can refer to from a scope. `checker.md` describes lookup,
/// and defines the terms *item*, *lookup path*, *step* and *shadow*.
///

#include "slang-remastered/front-end/hir/slang-remastered-decls.h"

namespace SlangRemastered
{

/// One step of a lookup path: a move from one scope to another.
///
struct LookupStep
{
    enum class Kind : uint8_t
    {
        /// A step from a scope to its parent.
        ///
        Parent,

        /// A step from a scope to a scope that it imports.
        ///
        Import,
    };

    Kind kind = Kind::Parent;

    /// For a step of the kind `Import`, the index of the scope that the step goes to in
    /// `Scope::importedScopes` of the scope that the step leaves. It is 0 for a step of
    /// another kind.
    ///
    Index importedScopeIndex = 0;

    bool operator==(const LookupStep& other) const
    {
        return kind == other.kind && importedScopeIndex == other.importedScopeIndex;
    }
};

/// A lookup path: the steps that lead from the scope in which a lookup starts to the
/// scope that holds a declaration, in order. A path without steps leads to a declaration
/// of the starting scope.
///
struct LookupPath
{
    List<LookupStep> steps;
};

/// An item: one declaration that a name can refer to, with every lookup path by which
/// the lookup reached it.
///
struct LookupItem
{
    /// The binding of the declaration.
    ///
    const DeclBinding* binding = nullptr;

    /// The lookup paths that lead to the declaration, of which there is at least one.
    ///
    List<LookupPath> paths;
};

/// What the items of a lookup result amount to.
///
enum class LookupResultKind
{
    /// The lookup found no item.
    ///
    NotFound,

    /// The lookup found one item that no other item shadows.
    ///
    OneItem,

    /// The lookup found several items that no other item shadows, and each of them is
    /// overloadable.
    ///
    OverloadSet,

    /// The lookup found several items that no other item shadows, and one of them is
    /// not overloadable, so the name does not say which declaration it means.
    ///
    Ambiguous,
};

/// The result of a lookup.
///
struct LookupResult
{
    LookupResultKind kind = LookupResultKind::NotFound;

    /// The items that the lookup found and that no other item shadows, in the order in
    /// which the lookup reached them: the items of a scope before those of the scopes
    /// that it imports, and both before the items of its parent.
    ///
    List<LookupItem> items;
};

/// Look up `name` from the scope `startingScope`.
///
/// The lookup reaches the declarations of `startingScope`, of each scope around it, and
/// of each scope that one of those scopes imports. It does not look at the members of a
/// type that a scope on the way belongs to through a base, and it does not consider
/// whether a declaration is visible from `startingScope`.
///
/// `startingScope` must not be null, and `name` must not be empty.
///
LookupResult lookUpName(const Scope* startingScope, UnownedStringSlice name);

} // namespace SlangRemastered
