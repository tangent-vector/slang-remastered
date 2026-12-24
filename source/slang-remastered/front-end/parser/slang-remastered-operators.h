// slang-remastered-operators.h
#pragma once

///
/// This file declares what the parser asks about an operator token: which of the
/// operators of the grammar of terms its lexeme kind can be, how tightly it binds as an
/// infix operator, and which other infix operators can follow it in a term without
/// parentheses. The schema `slang-remastered-operator-defs.lua` states those facts, and
/// the chapter `spec/specification/parsing.md` defines the rules behind them.
///

#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h"

namespace SlangRemastered
{

// clang-format off
/// A group of infix operators that bind equally tightly.
///
/// The enumerators other than `Count` are the groups, from the group that binds most
/// tightly to the group that binds least tightly.
///
enum class InfixOperatorGroup : uint8_t
{
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/parser/slang-remastered-operator-defs.lua")
% for _, group in ipairs(schema.groups) do
    $(group.name),
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/parser/slang-remastered-operators.h.fiddle"
#endif // FIDDLE END

    /// The number of groups, which is not itself a group.
    ///
    Count,
};
// clang-format on

/// What the grammar of terms makes of the operator tokens of one lexeme kind.
///
/// The kind alone does not say which operator a token is: `-` is a prefix operator and
/// an infix operator. The fixity of a token, which the lexer assigns from the space
/// around it, says which of them the token is meant as.
///
struct OperatorInfo
{
    /// Is a token of the kind a prefix operator of the grammar when its fixity is prefix?
    ///
    bool isPrefixOperator;

    /// Is a token of the kind a postfix operator of the grammar when its fixity is
    /// postfix?
    ///
    bool isPostfixOperator;

    /// Is a token of the kind a compound assignment operator, such as `+=`, when its
    /// fixity is infix?
    ///
    bool isCompoundAssignmentOperator;

    /// Is a token of the kind an infix operator of a group when its fixity is infix?
    ///
    bool isInfixOperatorOfGroup;

    /// The group of the infix operator, when `isInfixOperatorOfGroup` is true. It is
    /// `InfixOperatorGroup::Count` otherwise.
    ///
    InfixOperatorGroup infixGroup;

    /// The level of the group of the infix operator, when `isInfixOperatorOfGroup` is
    /// true. An operator of a higher level binds more tightly. The levels of the groups
    /// are the integers from `kLowestInfixGroupLevel` to `kHighestInfixGroupLevel`. It
    /// is 0, which is the level of no group, otherwise.
    ///
    int infixLevel;
};

// clang-format off
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/parser/slang-remastered-operator-defs.lua")
/// The lowest level of a group of infix operators.
///
inline constexpr int kLowestInfixGroupLevel = $(schema.groups[#schema.groups].level);

/// The highest level of a group of infix operators.
///
inline constexpr int kHighestInfixGroupLevel = $(schema.groups[1].level);
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 1
#include "slang-remastered/front-end/parser/slang-remastered-operators.h.fiddle"
#endif // FIDDLE END
// clang-format on

/// Get what the grammar of terms makes of the operator tokens of the kind `operatorKind`.
///
/// `operatorKind` must be a lexeme kind of the class `Operator`. The result has static
/// storage duration.
///
const OperatorInfo& getOperatorInfo(LexemeKind operatorKind);

/// Do two infix operators need parentheses when the second directly follows the operand
/// that the first is followed by?
///
/// `firstGroup` is the group of the operator `P` and `secondGroup` the group of the
/// operator `Q` of a term `a P b Q c` that has no parentheses. The answer for a pair of
/// groups can differ from the answer for the same groups in the other order.
///
bool doesMixNeedParentheses(InfixOperatorGroup firstGroup, InfixOperatorGroup secondGroup);

} // namespace SlangRemastered
