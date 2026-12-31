-- slang-remastered-body-defs.lua

--
-- # The Node Classes of Bodies
--
-- This file is the schema of the body nodes of the HIR of the remastered front end: the
-- checked expressions and statements. It states which node classes there are, and no
-- other file does. `hir.md`, beside this file, defines the terms *body node*,
-- *expression*, *statement* and *place*, and `../front-end.md` defines the term *text
-- template*.
--
-- A text template that loads this file gets a table with the key `classes`, which lists
-- every node class in an order in which each class is directly followed by the classes
-- that it contains. An entry is a table with the following keys:
--
-- - `name` is the name of the class.
-- - `parent` is the entry of the class that the class is a member of, or `nil`.
-- - `isAbstract` says whether the class has members. No node has an abstract class as
--   its class.
-- - `containedClassCount` is the number of classes that the class contains, without the
--   class itself.
--

--
-- ## The Definitions
--
-- `definitions` is the part of this file that a change to the HIR edits. A definition
-- with further definitions as its positional entries defines an abstract class, and
-- those entries define its members. Any other definition defines a concrete class.
-- `hir.md` says what a node of each class means, and which parts it has.
--
local definitions = {
    { class = "Expr",
        { class = "ValueExpr" },
        { class = "ThisExpr" },
        { class = "Read" },
        { class = "Call" },
        { class = "Member" },
        { class = "MakeTuple" },
        { class = "ErrorExpr" },
    },
    { class = "Stmt",
        { class = "LocalLet" },
        { class = "LocalVar" },
        { class = "Write" },
        { class = "ExprStmt" },
        { class = "BlockStmt" },
        { class = "If" },
        { class = "While" },
        { class = "Return" },
        { class = "Break" },
        { class = "Continue" },
        { class = "ErrorStmt" },
    },
}

--
-- ## Listing the Classes
--
-- The rest of this file computes the table that the comment at the head of the file
-- describes from the definitions, and checks each definition on the way.
--

local classes = {}
local classesByName = {}

-- Add the class that `definition` defines, as a member of `parent`, and then the
-- classes that the positional entries of `definition` define, so that a class and the
-- classes that it contains are consecutive entries of `classes`.
--
local function addClass(definition, parent)
    local class = {
        name = definition.class,
        parent = parent,
        isAbstract = #definition > 0,
    }
    assert(type(class.name) == "string" and class.name:find("^%u%w*$"),
        "a definition of the body schema has the name " .. tostring(class.name) ..
        ", which is not an upper-case letter followed by letters and digits")
    assert(classesByName[class.name] == nil, "two node classes of bodies have the name `" .. class.name .. "`")
    classesByName[class.name] = class

    table.insert(classes, class)
    local classCountBeforeMembers = #classes
    for _, memberDefinition in ipairs(definition) do
        addClass(memberDefinition, class)
    end
    class.containedClassCount = #classes - classCountBeforeMembers
end

for _, definition in ipairs(definitions) do
    addClass(definition, nil)
end

return { classes = classes }
