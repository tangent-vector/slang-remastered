// slang-remastered-lexeme-kinds.h
#pragma once

///
/// This file declares, for C++ code, the lexeme kinds and the lexeme classes that the
/// schema `slang-remastered-lexeme-defs.lua` defines, and the name and the description of
/// each lexeme kind. `lexer.md` defines the terms *lexeme kind* and *lexeme class*.
///

//
// Each part of this file that depends on the kinds and the classes of the schema is a
// text template, between an `#if 0` line and the `#endif` line that matches it, from
// which the build generates the code that the C++ compiler reads in its place.
// `../front-end.md` defines text templates and schemas, and says how the build evaluates
// a text template. A change that adds a kind or a class therefore edits the schema, and
// not this file. The comments `// clang-format off` and `// clang-format on` keep the
// formatter from rewriting the lines of the text templates between them.
//

#include "core/slang-common.h"

namespace SlangRemastered
{

// clang-format off
/// The kind of a lexeme: what the lexeme is, as specifically as the lexer distinguishes
/// lexemes.
///
/// Every lexeme has exactly one kind, and the enumerators other than `Count` are the
/// kinds. The values of the kinds are the integers from zero to one less than the value
/// of `Count`, and the kinds that a lexeme class contains have consecutive values. A
/// client cannot rely on anything else about the value of a kind, such as which of two
/// kinds has the lower value, because a change to the schema can alter it.
///
enum class LexemeKind : uint32_t
{
    // The kinds that a class contains have consecutive values because the schema lists
    // the kinds in an order in which the kinds that each class contains are consecutive,
    // and the text template writes an enumerator for each kind in that order. The schema
    // can give no kind the name `Count`, because the C++ compiler would report the
    // enumerator `Count` below as a redefinition.
    //
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/lexer/slang-remastered-lexeme-defs.lua")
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

/// A set of lexeme kinds whose values are consecutive.
///
/// The kinds that a lexeme class contains have consecutive values, so a range can
/// represent a lexeme class. The constants of the namespace `LexemeClasses` are the
/// ranges of the lexeme classes that the schema `slang-remastered-lexeme-defs.lua`
/// defines.
///
class LexemeKindRange
{
public:
    /// Create the range of the `kindCount` kinds whose values begin at the value of
    /// `firstKind`.
    ///
    /// `firstKind` must be a lexeme kind, `kindCount` must be at least 1, and the value of
    /// `firstKind` plus `kindCount` must be at most the value of `LexemeKind::Count`. Which
    /// kinds besides `firstKind` the range contains depends on the values of the kinds, and
    /// the documentation of `LexemeKind` says what a client can rely on about those values.
    ///
    constexpr LexemeKindRange(LexemeKind firstKind, uint32_t kindCount)
        : m_firstKind(firstKind), m_kindCount(kindCount)
    {
        // The third assertion tests the third requirement as a subtraction, because the sum
        // of the value of `firstKind` and `kindCount` can wrap around. The first assertion
        // keeps that subtraction from wrapping around. A failed assertion is not a constant
        // expression, so the compiler rejects a `constexpr` range that breaks a requirement.
        //
        SLANG_RELEASE_ASSERT(uint32_t(firstKind) < uint32_t(LexemeKind::Count));
        SLANG_RELEASE_ASSERT(kindCount >= 1);
        SLANG_RELEASE_ASSERT(kindCount <= uint32_t(LexemeKind::Count) - uint32_t(firstKind));
    }

    /// Does this range contain the given kind?
    ///
    /// `kind` can be any enumerator of `LexemeKind`. No range contains
    /// `LexemeKind::Count`, which is not a kind.
    ///
    constexpr bool contains(LexemeKind kind) const
    {
        // The range contains `kind` when the value of `kind` is at least the value of
        // `m_firstKind`, and less than that value plus `m_kindCount`. One comparison of
        // the offset of `kind` from `m_firstKind` tests both bounds. The subtraction is
        // unsigned, so for a `kind` below `m_firstKind` the offset wraps around to at
        // least 2^32 minus the value of `m_firstKind`. That number is at least
        // `m_kindCount`, because the constructor ensures that the value of `m_firstKind`
        // plus `m_kindCount` is at most the value of `LexemeKind::Count`.
        //
        const uint32_t kindOffsetFromFirstKind = uint32_t(kind) - uint32_t(m_firstKind);
        return kindOffsetFromFirstKind < m_kindCount;
    }

private:
    /// The kind of this range that has the lowest value.
    ///
    LexemeKind m_firstKind;

    /// The number of kinds that this range contains.
    ///
    uint32_t m_kindCount;
};

/// The range of each lexeme class that the schema `slang-remastered-lexeme-defs.lua`
/// defines, under the name that the schema gives the class, with the prefix `k`.
///
/// The constants have a namespace of their own, so that the name of a constant needs no
/// word that marks it as a lexeme class, as in `LexemeClasses::kTrivia`.
///
namespace LexemeClasses
{
// clang-format off
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/lexer/slang-remastered-lexeme-defs.lua")
% for _, class in ipairs(schema.classes) do
inline constexpr LexemeKindRange k$(class.name){LexemeKind::$(class.firstKind.name), $(class.kindCount)};
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 1
#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h.fiddle"
#endif // FIDDLE END
// clang-format on
} // namespace LexemeClasses

/// Get the description of a lexeme kind.
///
/// The description is the phrase by which a diagnostic names a lexeme of the kind, such
/// as `line break`. The returned string has static storage duration.
///
/// `kind` must be a lexeme kind, and not `LexemeKind::Count`.
///
inline const char* getLexemeKindDescription(LexemeKind kind)
{
    // The text template below writes the descriptions in the order in which the text
    // template of `LexemeKind` writes the enumerators, so the description of a kind is
    // the entry of this table at the value of the kind. The schema states that a
    // description needs no escape in a string literal, so the text template writes each
    // one between quotation marks as it is.
    //

    // clang-format off
    static constexpr const char* kDescriptions[] = {
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/lexer/slang-remastered-lexeme-defs.lua")
% for _, kind in ipairs(schema.kinds) do
        "$(kind.description)",
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 2
#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h.fiddle"
#endif // FIDDLE END
    };
    // clang-format on
    static_assert(
        uint32_t(SLANG_COUNT_OF(kDescriptions)) == uint32_t(LexemeKind::Count),
        "the table needs one description for each lexeme kind");

    SLANG_RELEASE_ASSERT(uint32_t(kind) < uint32_t(LexemeKind::Count));
    return kDescriptions[uint32_t(kind)];
}

/// Get the name of a lexeme kind.
///
/// The name is the name that the schema `slang-remastered-lexeme-defs.lua` gives the
/// kind, which is also the name of its enumerator, such as `LineBreak`. The returned
/// string has static storage duration.
///
/// `kind` must be a lexeme kind, and not `LexemeKind::Count`.
///
inline const char* getLexemeKindName(LexemeKind kind)
{
    // The text template below writes the names in the order in which the text template
    // of `LexemeKind` writes the enumerators, so the name of a kind is the entry of this
    // table at the value of the kind.
    //

    // clang-format off
    static constexpr const char* kNames[] = {
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/lexer/slang-remastered-lexeme-defs.lua")
% for _, kind in ipairs(schema.kinds) do
        "$(kind.name)",
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 3
#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h.fiddle"
#endif // FIDDLE END
    };
    // clang-format on
    static_assert(
        uint32_t(SLANG_COUNT_OF(kNames)) == uint32_t(LexemeKind::Count),
        "the table needs one name for each lexeme kind");

    SLANG_RELEASE_ASSERT(uint32_t(kind) < uint32_t(LexemeKind::Count));
    return kNames[uint32_t(kind)];
}

} // namespace SlangRemastered
