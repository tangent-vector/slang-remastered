-- hir-node-defs.lua

--
-- This file is the node schema of the high-level intermediate representation (HIR) of
-- the remastered front end. `node-schema.lua` describes the form of a node schema.
--
-- The classes below are placeholders. The front end has no checker yet, and the classes
-- of the HIR belong to the changes that add the checker. Until then, the placeholders
-- show that the build generates code for a second schema beside that of the concrete
-- syntax tree.
--

local nodeSchema = require("source/slang-remastered/front-end/schema/node-schema.lua")

return nodeSchema.defineNodeClasses("HIR", function(_ENV)
    Node = NodeClass{abstract = true}

    PlaceholderValue = NodeClass{Node, abstract = true}

    PlaceholderConstant = NodeClass{PlaceholderValue, "placeholder constant", fields = {
        {"value", Value("int")} }}

    PlaceholderSum = NodeClass{PlaceholderValue, "placeholder sum", fields = {
        {"terms", ChildList(PlaceholderValue)} }}

    PlaceholderUse = NodeClass{Node, "placeholder use", fields = {
        {"value", Child(PlaceholderValue)} }}
end)
