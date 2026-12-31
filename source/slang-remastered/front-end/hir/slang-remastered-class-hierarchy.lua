-- slang-remastered-class-hierarchy.lua

--
-- # Class Hierarchies of the HIR Schemas
--
-- Each schema of the HIR defines a hierarchy of classes as a list of nested
-- definitions. A definition is a table that names its class in the field `class`, and
-- each positional entry of a definition is the definition of a class that the class
-- contains. A class whose definition has such entries is abstract, and every other
-- class is concrete.
--
-- This file returns one function, `listClasses`, which turns such definitions into the
-- list of the classes that they define. The code that the build generates from a
-- schema relies on the order of that list: a class is directly followed by the classes
-- that it contains, at any depth. The classes that a class contains are therefore the
-- `containedClassCount` entries that follow it, and the test of whether one class
-- contains another, which `slang-remastered-class-hierarchy.h` declares, compares
-- positions.
--

-- List the classes that `definitions` define.
--
-- `nouns.schema` is the noun phrase that names the schema in an error message, as in
-- "the value schema", and `nouns.classes` is the plural noun phrase for its classes,
-- as in "node classes of values".
--
-- `completeClass(class, definition)` fills in the fields of `class` that are particular
-- to the schema, from `definition`. The function calls it once for each class, after
-- the call for the class that contains the class, and before the calls for the
-- classes that the class contains.
--
-- Returns the list of the classes, in the order that the comment at the top of this
-- file describes, and a table that maps the name of each class to the class. Each
-- class has the fields that `completeClass` gives it, and these:
--
-- - `name` is the name of the class.
-- - `parent` is the class that directly contains the class, or `nil`.
-- - `isAbstract` says whether the class is abstract.
-- - `containedClassCount` is the number of the classes that the class contains, at
--   any depth.
--
local function listClasses(definitions, nouns, completeClass)
    local classes = {}
    local classesByName = {}

    -- We add a class to `classes`, and then the classes that it contains, before we
    -- go on to the next definition. That gives the list its order.
    --
    local function addClass(definition, parent)
        local class = {
            name = definition.class,
            parent = parent,
            isAbstract = #definition > 0,
        }
        assert(type(class.name) == "string" and class.name:find("^%u%w*$"),
            "a definition of " .. nouns.schema .. " has the name " .. tostring(class.name) ..
            ", which is not an upper-case letter followed by letters and digits")
        assert(classesByName[class.name] == nil,
            "two " .. nouns.classes .. " have the name `" .. class.name .. "`")
        classesByName[class.name] = class
        completeClass(class, definition)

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
    return classes, classesByName
end

return { listClasses = listClasses }
