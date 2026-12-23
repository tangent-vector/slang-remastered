// slang-remastered-lexeme-kinds.h
#pragma once

///
/// This file declares the lexeme kinds and the lexeme classes of the remastered front
/// end, which `lexer.md` defines, and the description of each lexeme kind.
///
/// The schema `lexeme-defs.lua` states the kinds and the classes. The build generates,
/// from that schema, the parts of this file that depend on them: each such part is a
/// template for the `slang-fiddle` tool, between an `#if 0` line and the `#endif` line
/// that matches it. A change that adds a kind or a class therefore edits the schema, and
/// not this file.
///

#include "core/slang-common.h"

namespace SlangRemastered
{

// clang-format off
/// The kind of a lexeme: what the lexeme is, as specifically as the lexer distinguishes
/// lexemes.
///
/// Every lexeme has exactly one kind. The enumerators other than `Count` are the kinds,
/// in the order in which the schema defines them, so the kinds of a lexeme class have
/// consecutive values.
///
enum class LexemeKind
{
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/lexer/lexeme-defs.lua")
% for _, kind in ipairs(schema.kinds) do
    $(kind.name),
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h.fiddle"
#endif // FIDDLE END

    /// The number of lexeme kinds, which is not itself a kind.
    ///
    Count,
};
// clang-format on

/// A set of lexeme kinds that the schema names, such as the kinds of trivia.
///
/// The kinds of a lexeme class have consecutive values, so a `LexemeClass` identifies its
/// kinds by the first of them and by their number.
///
struct LexemeClass
{
    /// Does this class hold the given kind?
    ///
    constexpr bool contains(LexemeKind kind) const
    {
        // The class holds `kind` when the value of `kind` is at least the value of
        // `firstKind`, and less than that value plus `kindCount`. We test both bounds
        // with one comparison: the subtraction is unsigned, so for a value below the
        // value of `firstKind` the difference wraps around to a number that is greater
        // than any `kindCount`.
        //
        return uint32_t(kind) - uint32_t(firstKind) < kindCount;
    }

    /// The kind of this class that has the lowest value.
    ///
    LexemeKind firstKind;

    /// The number of kinds that this class holds.
    ///
    uint32_t kindCount;
};

/// The lexeme classes that the schema defines, each under the name that the schema gives
/// it, with the prefix `k`.
///
namespace LexemeClasses
{
// clang-format off
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/lexer/lexeme-defs.lua")
% for _, class in ipairs(schema.classes) do
inline constexpr LexemeClass k$(class.name){LexemeKind::$(class.firstKind.name), $(class.kindCount)};
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 1
#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h.fiddle"
#endif // FIDDLE END
// clang-format on
} // namespace LexemeClasses

/// Get the description of a lexeme kind.
///
/// The description is the phrase by which a message for a user names a lexeme of the
/// kind, such as `line break`. The returned string has static storage duration.
///
/// `kind` must be a lexeme kind, and not `LexemeKind::Count`.
///
inline const char* getLexemeKindDescription(LexemeKind kind)
{
    // The schema lists the kinds in the order of their values, so the description of a
    // kind is the entry of this table at the value of the kind.
    //

    // clang-format off
    static constexpr const char* kDescriptions[] = {
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/lexer/lexeme-defs.lua")
% for _, kind in ipairs(schema.kinds) do
        $(string.format("%q", kind.description)),
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 2
#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h.fiddle"
#endif // FIDDLE END
    };
    // clang-format on

    SLANG_ASSERT(uint32_t(kind) < uint32_t(LexemeKind::Count));
    return kDescriptions[uint32_t(kind)];
}

} // namespace SlangRemastered
