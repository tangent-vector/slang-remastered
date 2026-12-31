-- slang-remastered-value-defs.lua

--
-- # The Node Classes of Values
--
-- This file is the schema of the values of the HIR of the remastered front end. It
-- states which node classes there are, and for each class its level, where its
-- classifier comes from, and which payload it holds, and no other file states any of
-- these. `hir.md`, beside this file, defines the terms *value*, *node class*,
-- *classifier*, *level*, *operand* and *payload*, and `../front-end.md` defines the term
-- *text template*.
--
-- A text template that loads this file gets a table with the key `classes`, which lists
-- every node class in an order in which each class is directly followed by the classes
-- that it contains. An entry is a table with the following keys:
--
-- - `name` is the name of the class.
-- - `parent` is the entry of the class that the class is a member of, or `nil`.
-- - `isAbstract` says whether the class has members. No value has an abstract class as
--   its class.
-- - `containedClassCount` is the number of classes that the class contains, without the
--   class itself.
-- - `level` is the level of every value of the class, as a number, or one of two
--   strings: `"computed"` when the level depends on the operands or on the payload of a
--   value, and `"any"` for the class of the error value, which stands in for a value of
--   whatever level its place needs.
-- - `classifier` says where the classifier of a value of the class comes from:
--   `"stored"` when it is the first operand of the value, `"derived"` when the checker
--   computes it on request, and `"none"` when a value of the class has none.
-- - `payload` names what a value of the class holds beside its operands: `"none"`,
--   `"binding"`, `"integer"`, `"float"`, `"boolean"`, `"string"`, `"passingMode"`, or
--   `"flags"`.
--
-- An abstract class has none of the last three keys.
--

--
-- ## The Definitions
--
-- `definitions` is the part of this file that a change to the HIR edits. A definition
-- with further definitions as its positional entries defines an abstract class, and
-- those entries define its members. Any other definition defines a concrete class, and
-- states its `level`. Its `classifier` is `"stored"`, and its `payload` is `"none"`,
-- unless it says otherwise.
--
local definitions = {
    --
    -- Universes and kinds
    --
    -- `Universe(n)` classifies every value of level `n`. `UniverseOfValues` is
    -- `Universe(0)`, and `SuccessorUniverse` of `Universe(n)` is `Universe(n + 1)`. The
    -- classifier of a universe is the next universe, which nothing has to store.
    --

    { class = "UniverseOfValues", level = 1, classifier = "derived" },
    { class = "SuccessorUniverse", level = "computed", classifier = "derived" },
    { class = "KindOfProperTypes", level = 2 },
    { class = "KindOfPropositions", level = 2 },
    { class = "KindOfInterfaces", level = 2 },
    { class = "KindOfContracts", level = 2 },

    --
    -- Other classifiers
    --
    -- A `FuncType` holds its result type, then the type of the errors that the function
    -- throws when the payload says that it throws any, and then one `FuncTypeParam` for
    -- each parameter. A `FuncTypeParam` holds the type of a parameter, and its passing
    -- mode as its payload. It is a part of the encoding of a `FuncType`, and no value in
    -- its own right, so it has no classifier.
    --

    { class = "TypeOfModules", level = 1 },
    { class = "FuncType", level = 1, payload = "flags" },
    { class = "FuncTypeParam", level = 1, classifier = "none", payload = "passingMode" },
    { class = "TupleType", level = 1 },

    --
    -- Paths
    --
    -- A path is a reference to a declaration. Its payload is the binding of the
    -- declaration, and a `StaticMemberRef` holds the path to the container of the
    -- declaration as its one operand. The classifier of a path follows from facts about
    -- the declaration, and its level from the content class of the declaration.
    --

    { class = "Path",
        { class = "DirectDeclRef", level = "computed", classifier = "derived", payload = "binding" },
        { class = "StaticMemberRef", level = "computed", classifier = "derived", payload = "binding" },
    },

    --
    -- Constants
    --

    { class = "IntValue", level = 0, payload = "integer" },
    { class = "FloatValue", level = 0, payload = "float" },
    { class = "BoolValue", level = 0, payload = "boolean" },
    { class = "StringValue", level = 0, payload = "string" },

    --
    -- Values that only the checker uses
    --

    { class = "ErrorValue", level = "any", classifier = "none" },
}

--
-- ## Listing the Classes
--
-- The rest of this file computes the table that the comment at the head of the file
-- describes from the definitions, and checks each definition on the way.
--

local classifierSources = { stored = true, derived = true, none = true }
local payloads = {
    none = true,
    binding = true,
    integer = true,
    float = true,
    boolean = true,
    string = true,
    passingMode = true,
    flags = true,
}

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
        "a definition of the value schema has the name " .. tostring(class.name) ..
        ", which is not an upper-case letter followed by letters and digits")
    assert(classesByName[class.name] == nil, "two node classes of values have the name `" .. class.name .. "`")
    classesByName[class.name] = class

    if class.isAbstract then
        assert(not (definition.level or definition.classifier or definition.payload),
            "value class `" .. class.name .. "` is abstract, and states a level, a classifier or a payload")
    else
        class.level = definition.level
        class.classifier = definition.classifier or "stored"
        class.payload = definition.payload or "none"
        local isLevelValid = class.level == "computed" or class.level == "any" or
            (math.type(class.level) == "integer" and class.level >= 0)
        assert(isLevelValid, "value class `" .. class.name .. "` states no valid level")
        assert(classifierSources[class.classifier],
            "value class `" .. class.name .. "` states the classifier source `" .. tostring(class.classifier) .. "`")
        assert(payloads[class.payload],
            "value class `" .. class.name .. "` states the payload `" .. tostring(class.payload) .. "`")
    end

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
