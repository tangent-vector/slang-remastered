// slang-remastered-lookup.cpp
#include "slang-remastered/front-end/checker/slang-remastered-lookup.h"

//
// # Lookup
//
// This file implements the lookup of a name, which `checker.md` describes.
//
// A lookup has three parts, one after another:
//
// - It gathers every item that the name can refer to, with the lookup paths that lead to
//   it, from the starting scope outward.
// - It removes each item that another item shadows.
// - It says what the remaining items amount to.
//
// The lookup gathers every item before it removes any, although an item of an outer
// scope is often shadowed, because the rule of shadowing speaks of all the paths of
// two items, and an item can have a path that the lookup reaches late. An item has a
// second path when the walk reaches its scope twice, as it does today for a module
// that the list of imported modules names twice.
//

namespace SlangRemastered
{

namespace
{

/// Add to `items` each declaration of `scope` that has the name `name`, as reached by
/// the lookup path `path`.
///
void addItemsOfScope(
    const Scope& scope,
    UnownedStringSlice name,
    const LookupPath& path,
    List<LookupItem>& items)
{
    for (const DeclBinding* binding : findBindingsWithName(scope, name))
    {
        // An item is one declaration, however many paths lead to it, so a declaration
        // that the lookup has already reached gets a further path and no further item.
        //
        LookupItem* item = nullptr;
        for (LookupItem& existingItem : items)
        {
            if (existingItem.binding == binding)
                item = &existingItem;
        }
        if (!item)
        {
            items.add(LookupItem());
            item = &items.getLast();
            item->binding = binding;
        }
        item->paths.add(path);
    }
}

/// Do the steps of `prefix` begin the steps of `path`, with at least one step of `path`
/// after them?
///
bool isStrictPrefixOf(const LookupPath& prefix, const LookupPath& path)
{
    const Index prefixStepCount = prefix.steps.getCount();
    if (prefixStepCount >= path.steps.getCount())
        return false;
    for (Index i = 0; i < prefixStepCount; i++)
    {
        if (!(prefix.steps[i] == path.steps[i]))
            return false;
    }
    return true;
}

/// Does `item` shadow `otherItem`?
///
bool doesItemShadow(const LookupItem& item, const LookupItem& otherItem)
{
    // An overloadable declaration shadows nothing: a function of an inner scope adds
    // to the functions of an outer scope with the same name, and does not hide them.
    //
    if (isOverloadable(item.binding))
        return false;

    // Any other declaration shadows a declaration when each path to that declaration
    // begins with all the steps of a path to the first one, and has at least one step
    // more.
    //
    for (const LookupPath& otherPath : otherItem.paths)
    {
        bool doesPathPassItem = false;
        for (const LookupPath& path : item.paths)
        {
            if (isStrictPrefixOf(path, otherPath))
                doesPathPassItem = true;
        }
        if (!doesPathPassItem)
            return false;
    }
    return true;
}

/// Does another item of `items` shadow `item`, which is one of them?
///
bool doesAnotherItemShadow(const List<LookupItem>& items, const LookupItem& item)
{
    for (const LookupItem& otherItem : items)
    {
        // An item does not shadow itself.
        //
        if (&otherItem == &item)
            continue;
        if (doesItemShadow(otherItem, item))
            return true;
    }
    return false;
}

/// Look up `name` from the scope `startingScope`, as `lookUpNameInsideExtension` does.
/// Both scopes of `extension` are null when no extension lies around the starting
/// scope, and the lookup then takes no step to an extended type.
///
LookupResult lookUpNameWithStepToExtendedType(
    const Scope* startingScope,
    UnownedStringSlice name,
    const ExtensionAroundLookup& extension)
{
    SLANG_ASSERT(startingScope);
    SLANG_ASSERT(name.getLength() != 0);

    // We walk from the starting scope outward, and keep the path from the starting
    // scope to the scope that the walk is in. From each scope on the way we also look
    // into the scopes that it imports, each of which is one further step away.
    //
    List<LookupItem> foundItems;
    LookupPath pathToScope;
    for (const Scope* scope = startingScope; scope; scope = scope->parent)
    {
        addItemsOfScope(*scope, name, pathToScope, foundItems);

        const ConstArrayView<const Scope*> importedScopes = scope->importedScopes;
        for (Index i = 0; i < importedScopes.getCount(); i++)
        {
            LookupPath pathToImportedScope = pathToScope;
            pathToImportedScope.steps.add(LookupStep::makeImportStep(i));
            addItemsOfScope(*importedScopes[i], name, pathToImportedScope, foundItems);
        }

        // From the member scope of an extension, the walk goes on to the member scope
        // of the extended type. The path to every scope farther out passes through that
        // step, so a member of the extended type shadows a declaration around the
        // extension, as a member of a type shadows a declaration around the type. The
        // member scope of the extension is null when no extension lies around the
        // starting scope, and no scope of the walk is null.
        //
        if (scope == extension.memberScopeOfExtension)
        {
            pathToScope.steps.add(LookupStep::makeExtendedTypeStep());
            addItemsOfScope(*extension.memberScopeOfExtendedType, name, pathToScope, foundItems);
        }
        pathToScope.steps.add(LookupStep::makeParentStep());
    }

    // An item that another item shadows is not a meaning of the name. We judge each
    // item against all that the lookup found. Shadowing is transitive, so it does no
    // harm that an item that we compare against is itself shadowed.
    //
    LookupResult result;
    bool isEveryItemOverloadable = true;
    for (const LookupItem& item : foundItems)
    {
        if (doesAnotherItemShadow(foundItems, item))
            continue;

        // A declaration stands in one scope, so a member of the extended type is a
        // declaration of the member scope of that type. That scope is null when no
        // extension lies around the starting scope, and the scope of no declaration is
        // null.
        //
        result.items.add(item);
        result.items.getLast().isMemberOfExtendedType =
            item.binding->scope == extension.memberScopeOfExtendedType;
        if (!isOverloadable(item.binding))
            isEveryItemOverloadable = false;
    }

    // One remaining item is the meaning of the name. Several are the candidates of a
    // call when each of them is overloadable, and leave the name ambiguous otherwise.
    //
    const Index itemCount = result.items.getCount();
    if (itemCount == 0)
        result.kind = LookupResultKind::NotFound;
    else if (itemCount == 1)
        result.kind = LookupResultKind::OneItem;
    else if (isEveryItemOverloadable)
        result.kind = LookupResultKind::OverloadSet;
    else
        result.kind = LookupResultKind::Ambiguous;
    return result;
}

} // namespace

LookupResult lookUpName(const Scope* startingScope, UnownedStringSlice name)
{
    return lookUpNameWithStepToExtendedType(startingScope, name, ExtensionAroundLookup());
}

LookupResult lookUpNameInsideExtension(
    const Scope* startingScope,
    UnownedStringSlice name,
    const ExtensionAroundLookup& extension)
{
    SLANG_ASSERT(extension.memberScopeOfExtension);
    SLANG_ASSERT(extension.memberScopeOfExtendedType);
    return lookUpNameWithStepToExtendedType(startingScope, name, extension);
}

bool doesLookupResultHoldRequirement(const LookupResult& result)
{
    for (const LookupItem& item : result.items)
    {
        if (isRequirementOfInterface(item.binding))
            return true;
    }
    return false;
}

} // namespace SlangRemastered
