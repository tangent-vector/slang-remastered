-- slang-remastered-node-schema.lua

--
-- This file defines the form in which a node schema is written, and computes from the
-- definitions of a schema what a text template needs in order to generate C++ code for
-- the node classes of the schema. `schema.md`, beside this file, defines the terms that
-- this file uses: node schema, prefix, node class, abstract, concrete, parent, root,
-- derive, is of, class hierarchy, tag, and tag range.
--
-- A node schema is a Lua file that makes one call of `defineNodeClasses` and returns the
-- result of the call:
--
--     local nodeSchema =
--         require("source/slang-remastered/front-end/schema/slang-remastered-node-schema.lua")
--
--     return nodeSchema.defineNodeClasses("Drawing", function(_ENV)
--         Shape = NodeClass{abstract = true}
--         Leaf = NodeClass{Shape, abstract = true}
--         Circle = NodeClass{Leaf, "circle"}
--         Square = NodeClass{Leaf, "square"}
--         Group = NodeClass{Shape, "group"}
--     end)
--
-- The first argument of the call is the prefix of the schema, and the second is a
-- function that defines the classes of the schema.
--
-- The function has one parameter, which has the name `_ENV`. Lua looks up every free name
-- of a function body in the variable `_ENV` that is in scope, which here is that
-- parameter. `defineNodeClasses` passes a table of its own as the argument, and through
-- that table it learns of each name that the function reads and of each name that it
-- assigns.
--
-- The body of the function holds one assignment for each node class, which is the
-- definition of the class. The name on the left of a definition is the name of the class.
-- The right side is a call of `NodeClass` that passes one table, the *property table* of
-- the class, which has up to three entries:
--
-- - The first positional entry is the parent of the class.
-- - The second positional entry is the description of the class, which is a phrase that
--   a message to a user can call a node of the class by.
-- - The entry `abstract` says whether the class is abstract. `abstract = true` makes the
--   class abstract, and a class is concrete otherwise. A property table can say that its
--   class is concrete with `abstract = false`.
--
-- The definitions are a flat list of assignments, in which each class names its parent,
-- and not tables nested in tables, as the definitions of the lexeme schema in `../lexer/`
-- are. A tree of node classes can be many levels deep. In the flat form, the definition
-- of a class has the same indentation however deep the class is in the tree, and a
-- schema can place the definition anywhere after the definition of the parent.
--
-- A schema keeps the following rules, and `defineNodeClasses` raises an error for a
-- schema that breaks one of them:
--
-- - The prefix has the form of an identifier.
-- - The schema defines at least one class. The first definition gives no parent, and the
--   class that it defines is the root. Every later definition gives a parent.
-- - A parent is a class that an earlier definition of the same schema defines, so a
--   schema defines each parent before its children. A parent is abstract.
-- - At least one concrete class derives from each abstract class.
-- - A concrete class has a description. An abstract class can have one.
-- - A description is a string that is not empty. It holds only printable ASCII characters
--   other than the quotation mark and the backslash, and it does not hold two question
--   marks in a row.
-- - The value of the entry `abstract` is `true` or `false`.
-- - A property table has no entry other than the three above.
-- - A schema defines each name once, and no class has the name `NodeClass`.
-- - The value of each definition is a table that the schema has passed to `NodeClass`,
--   and each table that the schema passes to `NodeClass` is the value of one definition.
-- - The function reads no free name other than `NodeClass` and the names of the classes
--   that the schema has defined so far. It cannot call a function of Lua's library by
--   a free name, such as `print`.
--
-- `defineNodeClasses` cannot check that the file returns the result of the call, and it
-- does not check that the parameter has the name `_ENV`. With another name, Lua looks
-- up the free names of the body among its global variables, where it finds no
-- `NodeClass`, so a call of `NodeClass` in the body fails with an error of Lua's own.
--

local nodeSchema = {}

--
-- # Checking a Schema
--
-- `defineNodeClasses` checks each rule in the list at the head of this file, and reports
-- a schema that breaks one by raising a Lua error. A text template that loads such a
-- schema then fails, and the build with it. The message of the error names the schema by
-- its prefix, and says which rule the schema breaks. Only the message for a prefix that
-- is not an identifier differs, and the comment at that check says how.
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
    -- message: the mistake is in the schema, and not on a line of this file.
    error("node schema `" .. prefix .. "`: " .. string.format(format, ...), 0)
end

-- Does `text` have the form of an identifier: a letter or an underscore, and then
-- letters, digits, and underscores?
--
-- A keyword of C++ and an identifier that C++ reserves have that form as well, and the
-- function accepts both.
--
local function isIdentifier(text)
    return type(text) == "string" and text:match("^[%a_][%w_]*$") ~= nil
end

-- Raise an error for the schema with the prefix `prefix`, unless `description` can be the
-- description of the class with the name `name`.
--
-- A class can have no description, so the function accepts `nil`. Otherwise it accepts a
-- string that keeps the rule for a description in the list at the head of this file. A
-- text template can write such a string between quotation marks as a string literal of
-- C++, without an escape sequence.
--
local function checkDescription(prefix, name, description)
    if description == nil then
        return
    end

    check(type(description) == "string", prefix, "the description of `%s` is not a string", name)
    check(description ~= "", prefix, "the description of `%s` is empty", name)
    check(
        not description:find("[^ -~]"),
        prefix,
        "the description of `%s` has a character outside printable ASCII",
        name
    )
    check(
        not description:find('["\\]'),
        prefix,
        "the description of `%s` has a quotation mark or a backslash",
        name
    )

    -- Two question marks and the character after them can form a trigraph. GCC and Clang
    -- warn about a trigraph, and a build that treats warnings as errors then fails.
    check(
        not description:find("??", 1, true),
        prefix,
        "the description of `%s` has two question marks in a row",
        name
    )
end

--
-- # Defining the Classes of a Schema
--

-- The keys that a property table can have.
--
local PROPERTY_TABLE_KEYS = { [1] = true, [2] = true, abstract = true }

-- Define the node classes of one schema.
--
-- `prefix` is the prefix of the schema, and `define` is the function that defines its
-- classes. The comment at the head of this file describes both, and lists the rules that
-- a schema keeps.
--
-- Returns the class hierarchy of the schema, which is a table with these fields:
--
-- - `prefix`: the prefix
-- - `root`: the root class
-- - `classes`: every class, in the order in which a depth-first walk from the root
--   reaches the classes, so that a class comes before the classes that derive from it
-- - `concreteClasses`: the concrete classes, in the order of their tags, which is the
--   order in which the same walk reaches them
--
-- The walk visits the children of a class in the order of their definitions, so the
-- order of the definitions in a schema decides the order of both lists, and the tags.
--
-- A class is a table with these fields:
--
-- - `name`: the name of the class
-- - `description`: the description of the class, or `nil` for an abstract class whose
--   property table gives none
-- - `isAbstract`: `true` for an abstract class, and `false` for a concrete class
-- - `parent`: the parent class, or `nil` for the root
-- - `children`: the classes whose parent is the class, in the order of their definitions
-- - `tag`: the tag of a concrete class, or `nil` for an abstract class. The tag of a
--   concrete class is its position in `concreteClasses`, counted from 0.
-- - `firstConcreteClass` and `tagCount`: the tag range of the class, as the concrete
--   class that has the lowest tag of the range and the number of tags in the range
--
-- Raises an error when the schema breaks a rule.
--
function nodeSchema.defineNodeClasses(prefix, define)
    --
    -- We define the classes in three steps:
    --
    -- - We call `define` with an environment through which Lua tells us of each name that
    --   `define` reads and of each name that it assigns. Lua calls `getValueOfName` for
    --   the first, and `defineClass` for the second.
    -- - `defineClass` checks one definition when Lua carries the definition out, and adds
    --   the class to the tree of classes.
    -- - When `define` has returned, `listClassAndAssignTags` walks the finished tree. It
    --   lists the classes, and gives each class its tag range.
    --

    -- A message of `check` names the schema by its prefix, which a prefix that is not an
    -- identifier cannot do, so this message gives the rejected value in its place.
    if not isIdentifier(prefix) then
        error("node schema: the prefix `" .. tostring(prefix) .. "` is not an identifier", 0)
    end

    -- We keep the state of one call in local variables, so that Lua code can call the
    -- function any number of times in one Lua state, and no call affects another.
    -- `classesByName` holds each class that the schema has defined so far, and
    -- `isDefinedClass` has each of those classes as a key, so that `defineClass` can
    -- tell a class of this schema from any other value that a property table gives as
    -- its parent.
    local root = nil
    local classesByName = {}
    local isDefinedClass = {}

    -- An *unassigned property table* is a table that the schema has passed to
    -- `NodeClass`, and that is not yet the value of a definition. We record each one
    -- here, so that `defineClass` can tell an unassigned property table from any other
    -- value that a schema assigns to a name.
    local isUnassignedPropertyTable = {}

    --
    -- ## The Function `NodeClass`
    --

    -- Record `propertyTable` as an unassigned property table, and return it, so that the
    -- assignment whose right side is the call passes it on to `defineClass`.
    --
    local function NodeClass(propertyTable)
        check(type(propertyTable) == "table", prefix, "`NodeClass` takes a table")
        isUnassignedPropertyTable[propertyTable] = true
        return propertyTable
    end

    --
    -- ## Defining One Class
    --

    -- Define the class `name` from `propertyTable`, which is the value that the schema
    -- assigns to the name.
    --
    -- Raises an error unless the value is an unassigned property table, and when the
    -- definition breaks another rule.
    --
    local function defineClass(name, propertyTable)
        -- `getValueOfName` answers the name `NodeClass` with the function of that name,
        -- so no later definition could name a class of that name as its parent.
        check(name ~= "NodeClass", prefix, "a class cannot have the name `NodeClass`")
        check(classesByName[name] == nil, prefix, "the schema defines `%s` twice", name)
        check(
            isUnassignedPropertyTable[propertyTable] ~= nil,
            prefix,
            "the value of `%s` is not a new call of `NodeClass`",
            name
        )
        isUnassignedPropertyTable[propertyTable] = nil

        -- A key that the form does not have is most often a misspelled one, such as
        -- `abstact`, and the class would silently be something other than what its
        -- author wrote.
        for key in pairs(propertyTable) do
            check(
                PROPERTY_TABLE_KEYS[key],
                prefix,
                "`%s` has the unknown key `%s`",
                name,
                tostring(key)
            )
        end

        -- A value of the wrong type, such as `abstract = 1`, would otherwise make a class
        -- that differs from what its author wrote, and nothing would report it.
        local description = propertyTable[2]
        checkDescription(prefix, name, description)
        local abstractEntry = propertyTable.abstract
        check(
            abstractEntry == nil or type(abstractEntry) == "boolean",
            prefix,
            "`abstract` of `%s` is neither `true` nor `false`",
            name
        )

        local class = {
            name = name,
            parent = propertyTable[1],
            description = description,
            isAbstract = abstractEntry == true,
            children = {},
        }

        -- A concrete class needs a description, because a message that names a node
        -- names it by the description of its class.
        if not class.isAbstract then
            check(description ~= nil, prefix, "the concrete class `%s` has no description", name)
        end

        -- The first class of the schema is its root, and it alone has no parent.
        if root == nil then
            check(class.parent == nil, prefix, "the first class, `%s`, has a parent", name)
            root = class
        else
            local parent = class.parent
            check(
                parent ~= nil,
                prefix,
                "`%s` has no parent, and only the first class of a schema has none",
                name
            )
            check(
                isDefinedClass[parent] ~= nil,
                prefix,
                "the parent of `%s` is not a class of the schema",
                name
            )

            -- We require a parent to be abstract, so that a concrete class has no class
            -- under it. Every node that is of a concrete class then has the tag of that
            -- class. Code that chooses what to do with a node by its tag, with one case
            -- for each concrete class, therefore reaches every node of a concrete class
            -- in the case for that class.
            check(
                parent.isAbstract,
                prefix,
                "the parent of `%s`, `%s`, is not abstract",
                name,
                parent.name
            )
            table.insert(parent.children, class)
        end

        classesByName[name] = class
        isDefinedClass[class] = true
    end

    --
    -- ## Running the Definitions
    --
    -- We call `define` with an environment that holds nothing itself, so that Lua calls
    -- `getValueOfName` for every name that `define` reads, and `defineClass` for every
    -- name that it assigns.
    --

    -- Get the value that the name `name` has for the function `define`.
    --
    -- `define` can read the name `NodeClass`, and the name of each class that the schema
    -- has defined so far. The function raises an error for any other name: a misspelled
    -- name, the name of a class whose definition comes later, and the name of a function
    -- of Lua's library, such as `print`, are all such names.
    --
    local function getValueOfName(name)
        if name == "NodeClass" then
            return NodeClass
        end

        local class = classesByName[name]
        check(
            class ~= nil,
            prefix,
            "`%s` is not the name of a class that the schema has defined so far",
            name
        )
        return class
    end

    -- Lua passes the environment as the first argument of each of the two functions in
    -- the table below, and neither `getValueOfName` nor `defineClass` needs it.
    define(setmetatable({}, {
        __index = function(_, name) return getValueOfName(name) end,
        __newindex = function(_, name, value) defineClass(name, value) end,
    }))

    -- `defineClass` never learns of a call of `NodeClass` whose result the schema
    -- assigns to a local variable, as in `local Circle = NodeClass{...}`, or to nothing,
    -- so such a call has defined no class.
    check(
        next(isUnassignedPropertyTable) == nil,
        prefix,
        "the schema calls `NodeClass` and does not assign the result to a name, or assigns "
            .. "it to a local variable"
    )
    check(root ~= nil, prefix, "the schema defines no class")

    --
    -- ## Listing the Classes and Assigning the Tags
    --
    -- We walk the tree of classes depth first, and visit the children of a class in the
    -- order of their definitions. The walk appends each class to `classes` when it
    -- reaches the class, and gives each concrete class the next tag. The concrete
    -- classes that are one class or derive from it then have consecutive tags, so that a
    -- test of whether a node is of that class is one test of whether the tag of the node
    -- is in a range of consecutive numbers.
    --

    local classes = {}
    local concreteClasses = {}

    -- List `class` and every class under it, and assign their tags and tag ranges.
    --
    -- The function appends those classes to `classes` in depth-first order, appends the
    -- concrete classes among them to `concreteClasses` in the same order, gives each of
    -- those concrete classes the next tag, and gives every one of those classes its tag
    -- range.
    --
    -- Raises an error when no concrete class derives from an abstract class among them.
    --
    local function listClassAndAssignTags(class)
        table.insert(classes, class)

        if not class.isAbstract then
            -- `defineClass` accepts only an abstract class as a parent, so a concrete
            -- class has no child, and its tag range holds its own tag alone.
            assert(#class.children == 0)

            -- The tags count from 0, so the next tag is the number of the concrete
            -- classes that have a tag already.
            class.tag = #concreteClasses
            table.insert(concreteClasses, class)
            class.firstConcreteClass = class
            class.tagCount = 1
            return
        end

        -- The concrete classes that derive from an abstract class are the ones that the
        -- walk of its children appends to `concreteClasses`.
        local concreteClassCountBeforeChildren = #concreteClasses
        for _, child in ipairs(class.children) do
            listClassAndAssignTags(child)
        end

        -- An abstract class with no concrete class under it has no tag to give its
        -- range a start, and no node can be of the class.
        class.tagCount = #concreteClasses - concreteClassCountBeforeChildren
        check(
            class.tagCount > 0,
            prefix,
            "no concrete class derives from the abstract class `%s`",
            class.name
        )

        -- A Lua list counts from 1, so the first class that the walk of the children
        -- appended is at the index one more than the count before the walk.
        class.firstConcreteClass = concreteClasses[concreteClassCountBeforeChildren + 1]
    end

    listClassAndAssignTags(root)

    return {
        prefix = prefix,
        root = root,
        classes = classes,
        concreteClasses = concreteClasses,
    }
end

return nodeSchema
