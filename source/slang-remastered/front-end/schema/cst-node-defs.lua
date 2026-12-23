-- cst-node-defs.lua

--
-- This file is the node schema of the concrete syntax tree (CST) of the remastered
-- front end. `node-schema.lua` describes the form of a node schema.
--
-- The classes below are placeholders. The front end has no parser yet, and the classes
-- of the CST belong to the changes that add the parser. Until then, the placeholders
-- give the build a schema to generate code from, with a class of each sort and a field
-- of each kind.
--

local nodeSchema = require("source/slang-remastered/front-end/schema/node-schema.lua")

return nodeSchema.defineNodeClasses("CST", function(_ENV)
    Node = NodeClass{abstract = true}

    PlaceholderLeaf = NodeClass{Node, "placeholder leaf", fields = {
        {"value", Value("int")} }}

    PlaceholderGroup = NodeClass{Node, abstract = true, fields = {
        {"label", Value("const char*")} }}

    PlaceholderPair = NodeClass{PlaceholderGroup, "placeholder pair", fields = {
        {"first", Child(Node)},
        {"second", Child(PlaceholderLeaf)} }}

    PlaceholderList = NodeClass{PlaceholderGroup, "placeholder list", fields = {
        {"elements", ChildList(Node)} }}
end)
