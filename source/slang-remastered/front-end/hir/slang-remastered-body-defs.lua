-- slang-remastered-body-defs.lua

--
-- # The Node Classes of Bodies
--
-- This file is the schema of the body nodes of the HIR of the remastered front end: the
-- checked expressions and statements, the cases of a checked `switch` statement, and
-- the clauses of a checked `do`-`catch` statement.
-- It states which node classes there are. The build generates code from this file
-- alone, and `hir.md` repeats its tables for a reader. `hir.md`, beside this file,
-- defines the terms *body node*, *expression*, *statement* and *place*, and
-- `../front-end.md` defines the term *text template*.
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
        { class = "Element" },
        { class = "BufferElement" },
        { class = "ParameterGroupElement" },
        { class = "Swizzle" },
        { class = "MakeTuple" },
        { class = "MakeArray" },
        { class = "MakeVector" },
        { class = "MakeVectorFromScalar" },
        { class = "Conditional" },
        { class = "DefaultValue" },
        { class = "Try" },
        { class = "ErrorExpr" },
    },
    { class = "Stmt",
        { class = "LocalLet" },
        { class = "LocalVar" },
        { class = "Write" },
        { class = "ExprStmt" },
        { class = "BlockStmt" },
        { class = "If" },
        { class = "Loop",
            { class = "While" },
            { class = "DoWhile" },
            { class = "For" },
            { class = "ForIn" },
        },
        { class = "Switch" },
        { class = "Return" },
        { class = "Break" },
        { class = "Continue" },
        { class = "Discard" },
        { class = "Defer" },
        { class = "Throw" },
        { class = "DoCatch" },
        { class = "ErrorStmt" },
    },
    { class = "SwitchCase" },
    { class = "CatchClause" },
}

--
-- ## Listing the Classes
--
-- The rest of this file computes the table that the comment at the head of the file
-- describes from the definitions, and checks each definition on the way.
--

local classHierarchy = require("source/slang-remastered/front-end/hir/slang-remastered-class-hierarchy.lua")

-- A definition of this schema states nothing about a class but its name and the
-- classes that it contains, so the classes need no further field.
--
local function completeClass(class, definition)
end

local classes = classHierarchy.listClasses(
    definitions,
    { schema = "the body schema", classes = "node classes of bodies" },
    completeClass)

return { classes = classes }
