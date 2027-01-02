// slang-remastered-lookup.h
#pragma once

///
/// This file declares the lookup of a name: the part of the checker that finds the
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

        /// A step from the member scope of an extension to the member scope of the type
        /// that the extension extends.
        ///
        ExtendedType,
    };

    Kind kind = Kind::Parent;

    /// For a step of the kind `Import`, the index of the scope that the step goes to in
    /// `Scope::importedScopes` of the scope that the step leaves. It is 0 for a step of
    /// another kind.
    ///
    Index importedScopeIndex = 0;

    /// Make the step from a scope to its parent.
    ///
    static LookupStep makeParentStep()
    {
        LookupStep step;
        step.kind = Kind::Parent;
        return step;
    }

    /// Make the step from a scope to the scope that it imports at the index
    /// `importedScopeIndex` of its `Scope::importedScopes`.
    ///
    static LookupStep makeImportStep(Index importedScopeIndex)
    {
        LookupStep step;
        step.kind = Kind::Import;
        step.importedScopeIndex = importedScopeIndex;
        return step;
    }

    /// Make the step from the member scope of an extension to the member scope of the
    /// type that the extension extends.
    ///
    static LookupStep makeExtendedTypeStep()
    {
        LookupStep step;
        step.kind = Kind::ExtendedType;
        return step;
    }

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

    /// Whether the declaration stands in the member scope of the extended type of the
    /// extension around the lookup. Code reaches such a declaration through the
    /// extended type, and any other declaration directly.
    ///
    bool isMemberOfExtendedType = false;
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
/// of each scope that one of those scopes imports. When the walk passes through the
/// member scope of a type, it does not reach the members that the type has through its
/// bases. Every declaration that it
/// reaches is visible from `startingScope`, whatever its visibility modifier says, and
/// the lookup does not consider whether the declaration is accessible there.
///
/// `startingScope` must not be null, and `name` must not be empty.
///
LookupResult lookUpName(const Scope* startingScope, UnownedStringSlice name);

/// The scopes of an extension around the starting scope of a lookup, through which the
/// lookup reaches the members of the type that the extension extends.
///
/// The code of an extension names a member of the extended type by its name alone, as
/// the code of the type itself does. The member scope of the extended type is no scope
/// around that code, so a lookup reaches it by a step of its own, from the member scope
/// of the extension.
///
struct ExtensionAroundLookup
{
    /// The member scope of the extension, which is the starting scope of the lookup or
    /// a scope around it.
    ///
    const Scope* memberScopeOfExtension = nullptr;

    /// The member scope of the type that the extension extends.
    ///
    const Scope* memberScopeOfExtendedType = nullptr;
};

/// Look up `name` from the scope `startingScope`, which lies in the body of the
/// extension whose scopes `extension` gives.
///
/// The lookup reaches what `lookUpName(startingScope, name)` reaches, and the
/// declarations of the member scope of the extended type as well. The walk goes from
/// the member scope of the extension to the member scope of the extended type, and from
/// there to the parent of the member scope of the extension. A member of the extended
/// type is therefore farther from the starting scope than a member of the extension,
/// and nearer than a declaration around the extension. The lookup sets
/// `LookupItem::isMemberOfExtendedType` of each item that is a member of the extended
/// type.
///
/// `startingScope` must not be null, `name` must not be empty, and neither scope of
/// `extension` may be null.
///
LookupResult lookUpNameInsideExtension(
    const Scope* startingScope,
    UnownedStringSlice name,
    const ExtensionAroundLookup& extension);

/// Does `result` hold a declaration that is a requirement of an interface?
///
bool doesLookupResultHoldRequirement(const LookupResult& result);

} // namespace SlangRemastered
