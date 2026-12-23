// slang-remastered-syntax-declarations.h
#pragma once

///
/// This file declares the syntax declarations of the remastered front end: the bindings
/// of names to productions of the grammar by which the parser recognizes a keyword.
/// `parser.md` defines the terms *syntax declaration*, *syntax class*, *keyword* and
/// *production*, and the schema `slang-remastered-syntax-declaration-defs.lua` states
/// which syntax declarations there are.
///
/// The language reserves no word, so nothing in this file says that an identifier is a
/// keyword. An identifier is a keyword at a place in the source where the parser looks
/// for syntax of one syntax class, finds a syntax declaration of that class with the
/// name of the identifier, and finds no declaration of the same name in the source text
/// that hides the syntax declaration there.
///

#include "slang-remastered/front-end/cst/slang-remastered-cst-nodes.h"

namespace SlangRemastered
{

// clang-format off
/// A syntax class: the nonterminal of the grammar at which the parser looks for a
/// keyword.
///
/// The enumerators other than `Count` are the syntax classes.
///
enum class SyntaxClass : uint8_t
{
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/parser/slang-remastered-syntax-declaration-defs.lua")
% for _, class in ipairs(schema.classes) do
    $(class.name),
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/parser/slang-remastered-syntax-declarations.h.fiddle"
#endif // FIDDLE END

    /// The number of syntax classes, which is not itself a class.
    ///
    Count,
};
// clang-format on

/// A syntax declaration: the binding of a name to a production of the grammar, for one
/// syntax class.
///
struct SyntaxDeclaration
{
    /// The name of the declaration, which is the spelling of the keyword.
    ///
    const char* name;

    /// The syntax class of the declaration.
    ///
    SyntaxClass syntaxClass;

    /// The node class whose production the keyword begins. It is an abstract class
    /// where what follows the keyword decides the class of the node.
    ///
    CSTNodeClass production;
};

/// Find the syntax declaration with the name `name` and the syntax class `syntaxClass`.
///
/// Returns null when there is none. The result has static storage duration.
///
const SyntaxDeclaration* findSyntaxDeclaration(UnownedStringSlice name, SyntaxClass syntaxClass);

/// Does a syntax declaration of any syntax class have the name `name`?
///
bool hasSyntaxDeclarationWithName(UnownedStringSlice name);

} // namespace SlangRemastered
