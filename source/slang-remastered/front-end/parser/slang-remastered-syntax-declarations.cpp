// slang-remastered-syntax-declarations.cpp
#include "slang-remastered/front-end/parser/slang-remastered-syntax-declarations.h"

#include <string.h>

//
// This file holds the table of the syntax declarations, which a text template generates
// from the schema `slang-remastered-syntax-declaration-defs.lua`, and implements the two
// searches of the table. `../front-end.md` describes text templates.
//
// The schema lists the declarations in ascending order of their names, by the values of
// the bytes of the names, so the declarations of one name are consecutive entries of
// the table, and a binary search finds the first of them.
//

namespace SlangRemastered
{

namespace
{

// clang-format off
const SyntaxDeclaration kSyntaxDeclarations[] = {
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/parser/slang-remastered-syntax-declaration-defs.lua")
% for _, declaration in ipairs(schema.declarations) do
    {"$(declaration.name)", SyntaxClass::$(declaration.class), CSTNodeClass::$(declaration.production)},
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/parser/slang-remastered-syntax-declarations.cpp.fiddle"
#endif // FIDDLE END
};
// clang-format on

/// Is the name `left` before the name `right` in the order of the table: the order of
/// the values of their bytes, in which a name comes after each of its proper prefixes?
///
bool isNameBefore(UnownedStringSlice left, UnownedStringSlice right)
{
    const Index commonLength =
        left.getLength() < right.getLength() ? left.getLength() : right.getLength();
    const int comparison = memcmp(left.begin(), right.begin(), size_t(commonLength));
    if (comparison != 0)
        return comparison < 0;
    return left.getLength() < right.getLength();
}

/// Get the index of the first syntax declaration of the table whose name is not before
/// `name` in the order of the table. The result is the number of declarations when
/// every name is before `name`.
///
Index findFirstDeclarationNotBefore(UnownedStringSlice name)
{
    // The invariant of the search is that every declaration before `begin` has a name
    // before `name`, and that no declaration from `end` on has one.
    //
    Index begin = 0;
    Index end = Index(SLANG_COUNT_OF(kSyntaxDeclarations));
    while (begin < end)
    {
        const Index middle = begin + (end - begin) / 2;
        const UnownedStringSlice middleName(kSyntaxDeclarations[middle].name);
        if (isNameBefore(middleName, name))
            begin = middle + 1;
        else
            end = middle;
    }
    return begin;
}

} // namespace

const SyntaxDeclaration* findSyntaxDeclaration(UnownedStringSlice name, SyntaxClass syntaxClass)
{
    // The declarations with the name `name` begin at the index that the search returns,
    // and no two of them have the same class.
    //
    const Index declarationCount = Index(SLANG_COUNT_OF(kSyntaxDeclarations));
    for (Index index = findFirstDeclarationNotBefore(name); index < declarationCount; ++index)
    {
        const SyntaxDeclaration& declaration = kSyntaxDeclarations[index];
        if (UnownedStringSlice(declaration.name) != name)
            return nullptr;
        if (declaration.syntaxClass == syntaxClass)
            return &declaration;
    }
    return nullptr;
}

bool hasSyntaxDeclarationWithName(UnownedStringSlice name)
{
    const Index index = findFirstDeclarationNotBefore(name);
    if (index == Index(SLANG_COUNT_OF(kSyntaxDeclarations)))
        return false;
    return UnownedStringSlice(kSyntaxDeclarations[index].name) == name;
}

} // namespace SlangRemastered
