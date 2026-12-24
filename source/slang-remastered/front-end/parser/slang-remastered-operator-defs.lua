-- slang-remastered-operator-defs.lua

--
-- # The Operators of Terms
--
-- This file is the schema of the operators that the grammar of terms gives a meaning. It
-- states which operator tokens are prefix operators, postfix operators, infix operators
-- and compound assignment operators, how the infix operators group, and which mixes of
-- infix operators need parentheses. No other source file of the compiler states any of
-- these. The lexer's schema, `../lexer/slang-remastered-lexeme-defs.lua`, states which
-- operator tokens there are. The chapter `spec/specification/parsing.md` defines the
-- rules that this file encodes, and has tables of the same operators, groups and mixes,
-- so a change to this file changes the chapter as well. Nothing compares the two.
-- `../front-end.md` defines the term *text template*.
--
-- A text template that loads this file gets a table with three keys:
--
-- - `groups` lists the *groups* of infix operators, from the group that binds most
--   tightly to the group that binds least tightly. Each entry has the keys `name` and
--   `level`. The level of a group is its precedence: an operator of a group with a
--   higher level binds more tightly.
-- - `operators` lists the lexeme kinds of the class `Operator`, in the order of the
--   lexer's schema. Each entry has the key `kind`, which is the name of the lexeme
--   kind, the keys `isPrefix`, `isPostfix` and `isCompoundAssignment`, and the key
--   `group`, which is the entry of the group of the operator, or `nil` for a kind that
--   is no infix operator of a group.
-- - `mixesNeedingParentheses` is a table that has, for the name of each group, a table
--   whose keys are the names of the groups that an operator of the first group cannot
--   be followed by without parentheses.
--

local lexemeSchema = require("source/slang-remastered/front-end/lexer/slang-remastered-lexeme-defs.lua")

--
-- ## The Definitions
--

-- The groups of infix operators, from the highest level to the lowest, with the lexeme
-- kinds of the operators of each. The order is that of the language C. Each definition
-- states its level, as the table of the chapter does, and the level of a group is one
-- less than the level of the group before it.
--
local groupDefinitions = {
    { name = "Multiplicative", level = 11, "Asterisk", "Slash", "Percent" },
    { name = "Additive", level = 10, "Plus", "Minus" },
    { name = "Shift", level = 9, "LessThanLessThan", "GreaterThanGreaterThan" },
    { name = "Relational", level = 8, "LessThan", "LessThanEquals", "GreaterThan", "GreaterThanEquals" },
    { name = "Equality", level = 7, "EqualsEquals", "ExclamationMarkEquals" },
    { name = "BitwiseAnd", level = 6, "Ampersand" },
    { name = "BitwiseXor", level = 5, "Caret" },
    { name = "BitwiseOr", level = 4, "Pipe" },
    { name = "LogicalAnd", level = 3, "AmpersandAmpersand" },
    { name = "LogicalOr", level = 2, "PipePipe" },
}

-- The mixes that need parentheses. An entry gives a group and then the groups that an
-- operator of that group cannot be followed by: in the term `a P b Q c`, with no
-- parentheses, the operators `P` and `Q` are a mix that needs parentheses when the
-- entry of the group of `P` names the group of `Q`.
--
-- A mix needs parentheses exactly when at least two of the languages C, Swift and Rust
-- read `a P b Q c` as different trees, or one of them rejects it. The relation is not
-- symmetric: `a & b * c` needs parentheses, and all three languages read `a * b & c`
-- alike. A group that names itself has operators that do not associate, so that
-- `a << b << c` and `a < b < c` need parentheses.
--
local mixDefinitions = {
    { "Multiplicative", "Shift" },
    { "Additive", "Shift", "BitwiseAnd" },
    { "Shift", "Multiplicative", "Additive", "Shift" },
    { "Relational", "Relational", "Equality", "BitwiseAnd", "BitwiseXor", "BitwiseOr" },
    { "Equality", "Relational", "Equality", "BitwiseAnd", "BitwiseXor", "BitwiseOr" },
    { "BitwiseAnd", "Multiplicative", "Additive", "Relational", "Equality" },
    { "BitwiseXor", "Additive", "Relational", "Equality" },
    { "BitwiseOr", "Additive", "Relational", "Equality", "BitwiseXor" },
}

-- The lexeme kinds of the prefix operators, of the postfix operators, and of the
-- compound assignment operators.
--
local prefixOperatorKinds = {
    "Minus", "Plus", "ExclamationMark", "Tilde", "PlusPlus", "MinusMinus", "Asterisk", "Ampersand",
}
local postfixOperatorKinds = { "PlusPlus", "MinusMinus", "Asterisk" }
local compoundAssignmentOperatorKinds = {
    "PlusEquals", "MinusEquals", "AsteriskEquals", "SlashEquals", "PercentEquals",
    "AmpersandEquals", "PipeEquals", "CaretEquals",
    "LessThanLessThanEquals", "GreaterThanGreaterThanEquals",
}

--
-- ## Listing the Operators
--

-- The lexeme kinds of the class `Operator`, which are consecutive entries of the list
-- of kinds of the lexer's schema, by name.
--
local operators = {}
local operatorsByKind = {}
for _, class in ipairs(lexemeSchema.classes) do
    if class.name == "Operator" then
        local firstIndex
        for index, kind in ipairs(lexemeSchema.kinds) do
            if kind == class.firstKind then
                firstIndex = index
            end
        end
        for index = firstIndex, firstIndex + class.kindCount - 1 do
            local operator = { kind = lexemeSchema.kinds[index].name }
            table.insert(operators, operator)
            operatorsByKind[operator.kind] = operator
        end
    end
end

-- Get the entry of `operators` for the lexeme kind `kind`, which a definition of this
-- file names.
--
local function getOperator(kind)
    return assert(operatorsByKind[kind], "the operator schema names " .. tostring(kind) ..
        ", which is not a lexeme kind of the class Operator")
end

local groups = {}
local groupsByName = {}
for index, definition in ipairs(groupDefinitions) do
    local group = { name = definition.name, level = definition.level }
    assert(index == 1 or group.level == groups[index - 1].level - 1,
        "the group " .. group.name .. " does not have the level below the level of the group before it")
    table.insert(groups, group)
    groupsByName[group.name] = group
    for _, kind in ipairs(definition) do
        local operator = getOperator(kind)
        assert(operator.group == nil, "the operator " .. kind .. " is in two groups")
        operator.group = group
    end
end

for _, kind in ipairs(prefixOperatorKinds) do
    getOperator(kind).isPrefix = true
end
for _, kind in ipairs(postfixOperatorKinds) do
    getOperator(kind).isPostfix = true
end
for _, kind in ipairs(compoundAssignmentOperatorKinds) do
    local operator = getOperator(kind)
    assert(operator.group == nil, "the compound assignment operator " .. kind .. " is in a group")
    operator.isCompoundAssignment = true
end

local mixesNeedingParentheses = {}
for _, group in ipairs(groups) do
    mixesNeedingParentheses[group.name] = {}
end
for _, definition in ipairs(mixDefinitions) do
    local firstGroupName = definition[1]
    assert(groupsByName[firstGroupName], "a mix names the group " .. tostring(firstGroupName) .. ", which is not defined")
    for index = 2, #definition do
        local secondGroupName = definition[index]
        assert(groupsByName[secondGroupName], "a mix names the group " .. tostring(secondGroupName) .. ", which is not defined")
        mixesNeedingParentheses[firstGroupName][secondGroupName] = true
    end
end

return {
    groups = groups,
    operators = operators,
    mixesNeedingParentheses = mixesNeedingParentheses,
}
