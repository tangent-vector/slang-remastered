-- node-schema.lua

--
-- This file defines the form in which a node schema is written, and computes from a
-- node schema what the text templates that generate C++ code for it need to know.
-- `schema.md` defines the terms that this file uses: node schema, node class, tag, tag
-- range, and field.
--
-- A node schema is a Lua file that calls `defineNodeClasses` and returns its result:
--
--     local nodeSchema = require("source/slang-remastered/front-end/schema/node-schema.lua")
--
--     return nodeSchema.defineNodeClasses("Shape", function(_ENV)
--         Shape = NodeClass{abstract = true}
--         Leaf = NodeClass{Shape, abstract = true}
--         Circle = NodeClass{Leaf, "circle", fields = { {"radius", Value("float")} }}
--         Square = NodeClass{Leaf, "square", fields = { {"side", Value("float")} }}
--         Group = NodeClass{Shape, "group", fields = { {"members", ChildList(Shape)} }}
--     end)
--
-- The function that the schema passes holds one assignment for each node class. The
-- name on the left of an assignment is the name of the class, and the call of
-- `NodeClass` on its right is the specification of the class:
--
-- - The first positional entry is the parent of the class. Only the first class of a
--   schema, which is its root, has no parent.
-- - The second positional entry is the description of the class, which is a phrase that
--   a message to a user can call a node of the class by. A concrete class has one.
-- - `abstract = true` makes the class abstract. A class is concrete otherwise.
-- - `fields` lists the fields that the class adds to those of its parent. Each entry is
--   the name of a field and its kind, and the kind is a call of `Child`, of `ChildList`,
--   or of `Value`.
--
-- A specification can name only a class that an earlier assignment of the schema
-- defines, so a schema defines each parent before its children.
--

local M = {}

--
-- # Reporting a Mistake in a Schema
--
-- `defineNodeClasses` checks each rule that the form of a schema has, and reports a
-- schema that breaks one by raising a Lua error whose message names the schema and the
-- rule. A text template that loads such a schema then fails, and the build with it.
--

-- Raise an error for a schema, unless `condition` holds.
--
-- `prefix` is the prefix of the schema, and the arguments from `format` on are those of
-- `string.format` for the message.
--
local function check(condition, prefix, format, ...)
    if condition then
        return
    end

    -- We pass the level 0 so that Lua does not put a position in this file before the
    -- message: the mistake is in the schema, and not on a line of the helper.
    error("node schema `" .. prefix .. "`: " .. string.format(format, ...), 0)
end

-- Is `name` a name that C++ accepts as an identifier?
--
local function isIdentifier(name)
    return type(name) == "string" and name:match("^[%a_][%w_]*$") ~= nil
end

--
-- # Defining the Classes of a Schema
--

-- The keys that a specification of a node class can have.
local SPECIFICATION_KEYS = { [1] = true, [2] = true, abstract = true, fields = true }

-- Define the node classes of one schema.
--
-- `prefix` is the text that the generated C++ code puts before the name of each class
-- of the schema, such as `CST`. `define` is a function that defines the classes, in the
-- form that the comment at the head of this file describes.
--
-- Returns the schema, which is a table with these fields:
--
-- - `prefix`: the prefix
-- - `root`: the root class
-- - `classes`: every class, in depth-first order, so that a class comes before the
--   classes that derive from it
-- - `concreteClasses`: the concrete classes, in the order of their tags
--
-- A class is a table with these fields:
--
-- - `name`, `description`, and `isAbstract`: what the specification of the class gives
-- - `parent`: the parent class, or `nil` for the root
-- - `children`: the classes whose parent is the class, in the order of their definitions
-- - `fields`: the fields that the class adds to those of its parent
-- - `allFields`: the fields of a node of the class, which are the fields of each
--   ancestor, from the root down, and then the fields of the class
-- - `tag`: for a concrete class only, the tag of the class, which is a number from 0
-- - `firstConcreteClass` and `tagCount`: the tag range of the class, as the concrete
--   class that has the lowest tag of the range and the number of tags in the range
--
-- A field is a table with the fields `name` and `kind`. `kind` is `"Child"`,
-- `"ChildList"`, or `"Value"`. A field of the first two kinds has `childClass`, the
-- class of the nodes that it refers to, and a field of the third kind has `cppType`,
-- the C++ type of its value as the schema writes it.
--
-- Raises an error when `define` breaks a rule of the form of a schema.
--
function M.defineNodeClasses(prefix, define)
    assert(isIdentifier(prefix), "the prefix of a node schema must be an identifier")

    -- We keep the state of one schema in local variables of this call, so that a
    -- program can define any number of schemas, and none affects another.
    local classesByName = {}
    local definedClasses = {}
    local root = nil

    -- A specification is the table that `NodeClass` returns, until an assignment
    -- gives it a name. We record each one here, so that `defineClass` can tell a
    -- specification from any other value that a schema assigns to a name.
    local isUnnamedSpecification = {}

    -- A field kind is the table that `Child`, `ChildList`, or `Value` returns.
    local isFieldKind = {}

    -- ## The Functions That a Schema Calls
    --
    -- The function `define` can use the names of the following four functions, and the
    -- names of the classes that it has defined.

    local function NodeClass(specification)
        check(type(specification) == "table", prefix, "`NodeClass` takes a table")
        isUnnamedSpecification[specification] = true
        return specification
    end

    -- Make the kind of a field that refers to nodes of `childClass`.
    --
    -- `kindName` is `"Child"` or `"ChildList"`.
    --
    local function makeChildKind(kindName, childClass)
        check(
            definedClasses[childClass] ~= nil,
            prefix,
            "`%s` takes a class of the schema",
            kindName
        )
        local kind = { kind = kindName, childClass = childClass }
        isFieldKind[kind] = true
        return kind
    end

    local function Child(childClass)
        return makeChildKind("Child", childClass)
    end

    local function ChildList(childClass)
        return makeChildKind("ChildList", childClass)
    end

    local function Value(cppType)
        check(type(cppType) == "string", prefix, "`Value` takes the name of a C++ type")
        local kind = { kind = "Value", cppType = cppType }
        isFieldKind[kind] = true
        return kind
    end

    local schemaFunctions = {
        NodeClass = NodeClass,
        Child = Child,
        ChildList = ChildList,
        Value = Value,
    }

    -- ## Defining One Class

    -- Get the fields that the specification of the class `name` lists.
    --
    -- `inheritedFields` holds the fields of the ancestors of the class, which the names
    -- of the new fields must differ from.
    --
    local function readFields(name, specification, inheritedFields)
        local entries = specification.fields or {}
        check(type(entries) == "table", prefix, "`fields` of `%s` is not a list", name)

        local isFieldNameTaken = {}
        for _, field in ipairs(inheritedFields) do
            isFieldNameTaken[field.name] = true
        end

        local fields = {}
        for index, entry in ipairs(entries) do
            check(type(entry) == "table", prefix, "field %d of `%s` is not a table", index, name)
            local fieldName = entry[1]
            local kind = entry[2]
            check(
                isIdentifier(fieldName),
                prefix,
                "field %d of `%s` has no name that is an identifier",
                index,
                name
            )
            check(
                isFieldKind[kind] ~= nil,
                prefix,
                "the kind of the field `%s` of `%s` is not a call of `Child`, of `ChildList`, "
                    .. "or of `Value`",
                fieldName,
                name
            )
            check(
                not isFieldNameTaken[fieldName],
                prefix,
                "`%s` has two fields named `%s`, counting the fields of its ancestors",
                name,
                fieldName
            )
            isFieldNameTaken[fieldName] = true

            table.insert(fields, {
                name = fieldName,
                kind = kind.kind,
                childClass = kind.childClass,
                cppType = kind.cppType,
            })
        end
        return fields
    end

    -- Define the class `name` from `specification`, which is the value that the schema
    -- assigns to the name.
    --
    local function defineClass(name, specification)
        check(schemaFunctions[name] == nil, prefix, "a class cannot have the name `%s`", name)
        check(classesByName[name] == nil, prefix, "the schema defines `%s` twice", name)
        check(
            isUnnamedSpecification[specification] ~= nil,
            prefix,
            "the value of `%s` is not a new call of `NodeClass`",
            name
        )
        isUnnamedSpecification[specification] = nil

        -- A key that the form does not have is most often a misspelled one, such as
        -- `abstact`, and the class would silently be something other than what its
        -- author wrote.
        for key in pairs(specification) do
            check(
                SPECIFICATION_KEYS[key],
                prefix,
                "`%s` has the unknown key `%s`",
                name,
                tostring(key)
            )
        end

        local class = {
            name = name,
            parent = specification[1],
            description = specification[2],
            isAbstract = specification.abstract == true,
            children = {},
        }

        -- A concrete class needs a description, because a message that names a node
        -- names it by the description of its class.
        if not class.isAbstract then
            check(
                type(class.description) == "string",
                prefix,
                "the concrete class `%s` has no description",
                name
            )
        end

        -- The first class of the schema is its root, and every other class has a
        -- parent. We require a parent to be abstract. A concrete class then has no
        -- class under it, so its tag range is its own tag, and code that acts on a node
        -- by its tag has exactly one concrete class to consider for each tag.
        local inheritedFields = {}
        if root == nil then
            check(class.parent == nil, prefix, "the first class, `%s`, has a parent", name)
            root = class
        else
            local parent = class.parent
            check(
                definedClasses[parent] ~= nil,
                prefix,
                "the parent of `%s` is not a class of the schema",
                name
            )
            check(
                parent.isAbstract,
                prefix,
                "the parent of `%s`, `%s`, is not abstract",
                name,
                parent.name
            )
            table.insert(parent.children, class)
            inheritedFields = parent.allFields
        end

        class.fields = readFields(name, specification, inheritedFields)
        class.allFields = {}
        table.move(inheritedFields, 1, #inheritedFields, 1, class.allFields)
        table.move(class.fields, 1, #class.fields, #class.allFields + 1, class.allFields)

        classesByName[name] = class
        definedClasses[class] = true
    end

    -- ## Running the Definitions
    --
    -- We call `define` with an environment that holds nothing itself, so that Lua asks
    -- the two functions below for every name that `define` reads, and tells them of
    -- every name that it assigns.

    -- Get the value of `name` for the function `define`.
    --
    -- A name is the name of one of the four functions that a schema calls, or the name
    -- of a class that the schema has defined already. We report any other name, which
    -- is how a schema that names a class before the definition of the class fails.
    --
    local function readName(_, name)
        local schemaFunction = schemaFunctions[name]
        if schemaFunction ~= nil then
            return schemaFunction
        end

        local class = classesByName[name]
        check(class ~= nil, prefix, "the schema uses `%s` before it defines it", name)
        return class
    end

    define(setmetatable({}, {
        __index = readName,
        __newindex = function(_, name, specification)
            defineClass(name, specification)
        end,
    }))
    check(root ~= nil, prefix, "the schema defines no class")

    -- ## Assigning the Tags
    --
    -- We walk the tree of classes depth first, and give each concrete class the next
    -- tag when the walk reaches it. The concrete classes that derive from one class
    -- then have consecutive tags, so that a test of whether a node is of that class is
    -- one comparison of the node's tag with a range.

    local classes = {}
    local concreteClasses = {}

    local function assignTagRange(class)
        table.insert(classes, class)

        if not class.isAbstract then
            class.tag = #concreteClasses
            table.insert(concreteClasses, class)
            class.firstConcreteClass = class
            class.tagCount = 1
            return
        end

        local concreteClassCountBefore = #concreteClasses
        for _, child in ipairs(class.children) do
            assignTagRange(child)
        end

        -- An abstract class with no concrete class under it has no tag to give its
        -- range a start, and no node can be of the class.
        class.tagCount = #concreteClasses - concreteClassCountBefore
        check(
            class.tagCount > 0,
            prefix,
            "no concrete class derives from the abstract class `%s`",
            class.name
        )
        class.firstConcreteClass = concreteClasses[concreteClassCountBefore + 1]
    end

    assignTagRange(root)

    return {
        prefix = prefix,
        root = root,
        classes = classes,
        concreteClasses = concreteClasses,
    }
end

return M
