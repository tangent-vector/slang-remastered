-- slang-remastered-operator-defs.lua

--
-- # The Operators of Terms
--
-- This file is the schema of the operators that the grammar of terms gives a meaning. It
-- states which operator tokens are prefix operators, postfix operators and infix
-- operators, how the infix operators group, and which mixes of infix operators need
-- parentheses. No other source file of the compiler states any of these. The lexer's schema, `../lexer/slang-remastered-lexeme-defs.lua`, states which
-- operator tokens there are. The chapter `spec/specification/parsing.md` defines the
-- rules that this file encodes, and has tables of the same operators, groups and mixes,
-- so a change to this file changes the chapter as well. Nothing compares the two.
-- `../front-end.md` defines the term *text template*.
--
-- A text template that loads this file gets a table with four keys:
--
-- - `groups` lists the *groups* of infix operators, from the group that binds most
--   tightly to the group that binds least tightly. Each entry has the keys `name` and
--   `level`. The level of a group is its precedence: an operator of a group with a
--   higher level binds more tightly.
-- - `conditionalLevel` is the level of the conditional, which is the level of no group.
-- - `operators` lists the lexeme kinds of the class `Operator`, in the order of the
--   lexer's schema. Each entry has the key `kind`, which is the name of the lexeme
--   kind, the keys `isPrefix` and `isPostfix`, and the key `group`, which is the entry
--   of the group of the operator, or `nil` for a kind that is no infix operator.
-- - `mixesNeedingParentheses` is a table that has, for the name of each group, a table
--   whose keys are the names of the groups that an operator of the first group cannot
--   be followed by without parentheses.
--

local lexemeSchema = require("source/slang-remastered/front-end/lexer/slang-remastered-lexeme-defs.lua")

--
-- ## The Definitions
--

-- The level of the conditional. The conditional is no application of an infix operator
-- to two operands, so it is no group of this file, and the chapter gives it a level
-- among the levels of the groups all the same. An operator of a group with a higher
-- level binds more tightly than the conditional, and the operators of such a group
-- associate to the left. An operator of a group with a lower level takes a conditional
-- as its left operand and a whole term as its right operand, so it associates to the
-- right.
--
local conditionalLevel = 1

-- The groups of infix operators, from the highest level to the lowest, with the lexeme
-- kinds of the operators of each. The order is that of the language C. Each definition
-- states its level, as the table of the chapter does. The level of a group is the next
-- level below the level of the group before it, and no group has the level
-- `conditionalLevel`.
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
    { name = "CompoundAssignment", level = 0,
        "PlusEquals", "MinusEquals", "AsteriskEquals", "SlashEquals", "PercentEquals",
        "AmpersandEquals", "PipeEquals", "CaretEquals",
        "LessThanLessThanEquals", "GreaterThanGreaterThanEquals" },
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

-- The lexeme kinds of the prefix operators and of the postfix operators.
--
local prefixOperatorKinds = {
    "Minus", "Plus", "ExclamationMark", "Tilde", "PlusPlus", "MinusMinus", "Asterisk", "Ampersand",
}
local postfixOperatorKinds = { "PlusPlus", "MinusMinus", "Asterisk" }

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
    if index > 1 then
        local nextLevelBelow = groups[index - 1].level - 1
        if nextLevelBelow == conditionalLevel then
            nextLevelBelow = nextLevelBelow - 1
        end
        assert(group.level == nextLevelBelow,
            "the group " .. group.name .. " does not have the next level below the level of the group before it")
    end
    assert(group.level >= 0, "the group " .. group.name .. " has a negative level")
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
    conditionalLevel = conditionalLevel,
    operators = operators,
    mixesNeedingParentheses = mixesNeedingParentheses,
}
