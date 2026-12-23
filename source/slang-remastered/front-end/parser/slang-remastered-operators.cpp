// slang-remastered-operators.cpp
#include "slang-remastered/front-end/parser/slang-remastered-operators.h"

//
// This file holds the two tables behind the functions of `slang-remastered-operators.h`,
// which text templates generate from the schema `slang-remastered-operator-defs.lua`.
// `../front-end.md` describes text templates.
//

namespace SlangRemastered
{

namespace
{

// clang-format off

// The entry for each lexeme kind of the class `Operator`, in the order of the values of
// those kinds, so that the entry of a kind is at the offset of the kind from the first
// kind of the class. The schema lists the operators in that order.
//
const OperatorInfo kOperatorInfos[] = {
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/parser/slang-remastered-operator-defs.lua")
% local function toBool(value) return value and "true" or "false" end
% for _, operator in ipairs(schema.operators) do
%     local group = operator.group
    // $(operator.kind)
    {$(toBool(operator.isPrefix)), $(toBool(operator.isPostfix)), $(toBool(operator.isCompoundAssignment)), $(toBool(group)), InfixOperatorGroup::$(group and group.name or "Count"), $(group and group.level or 0)},
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/parser/slang-remastered-operators.cpp.fiddle"
#endif // FIDDLE END
};

// For each group, in the order of `InfixOperatorGroup`, whether an operator of the group
// needs parentheses when an operator of each group, in the same order, follows it.
//
const bool kDoGroupsNeedParentheses[][size_t(InfixOperatorGroup::Count)] = {
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/parser/slang-remastered-operator-defs.lua")
% for _, firstGroup in ipairs(schema.groups) do
    // $(firstGroup.name)
    {
%     for _, secondGroup in ipairs(schema.groups) do
        $(schema.mixesNeedingParentheses[firstGroup.name][secondGroup.name] and "true" or "false"),
%     end
    },
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 1
#include "slang-remastered/front-end/parser/slang-remastered-operators.cpp.fiddle"
#endif // FIDDLE END
};

// The lexeme kind of the first entry of `kOperatorInfos`.
//
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/parser/slang-remastered-operator-defs.lua")
const LexemeKind kFirstOperatorKind = LexemeKind::$(schema.operators[1].kind);
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 2
#include "slang-remastered/front-end/parser/slang-remastered-operators.cpp.fiddle"
#endif // FIDDLE END
// clang-format on

static_assert(
    SLANG_COUNT_OF(kDoGroupsNeedParentheses) == size_t(InfixOperatorGroup::Count),
    "the table needs one row for each group of infix operators");

} // namespace

const OperatorInfo& getOperatorInfo(LexemeKind operatorKind)
{
    // The class `Operator` is a range of consecutive kinds, and `kOperatorInfos` has an
    // entry for each kind of the range, in the same order, so the entry of a kind is at
    // the offset of the kind from the first kind of the range.
    //
    SLANG_RELEASE_ASSERT(LexemeClasses::kOperator.contains(operatorKind));
    const uint32_t offset = uint32_t(operatorKind) - uint32_t(kFirstOperatorKind);
    SLANG_RELEASE_ASSERT(offset < SLANG_COUNT_OF(kOperatorInfos));
    return kOperatorInfos[offset];
}

bool doInfixOperatorsNeedParentheses(InfixOperatorGroup firstGroup, InfixOperatorGroup secondGroup)
{
    SLANG_RELEASE_ASSERT(firstGroup < InfixOperatorGroup::Count);
    SLANG_RELEASE_ASSERT(secondGroup < InfixOperatorGroup::Count);
    return kDoGroupsNeedParentheses[size_t(firstGroup)][size_t(secondGroup)];
}

} // namespace SlangRemastered
