-- slang-remastered-value-defs.lua

--
-- # The Value Classes
--
-- This file is the schema of the values of the HIR of the remastered front end. It
-- states which value classes there are, and for each class its level, where its
-- classifier comes from, and which payload it holds. The build generates code from
-- this file alone, and `hir.md` repeats its table for a reader. `hir.md`, beside this
-- file, defines the terms *value*, *value class*, *classifier*, *level*, *operand* and
-- *payload*, and `../front-end.md` defines the term *text template*.
--
-- A text template that loads this file gets a table with the key `classes`, which lists
-- every value class in an order in which each class is directly followed by the classes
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
--   whatever level is needed where it stands.
-- - `classifier` says where the classifier of a value of the class comes from:
--   `"stored"` when it is the first operand of the value, `"derived"` when it can be
--   derived from the value, which does not hold it, and `"none"` when a value of the
--   class has none.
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
    -- `Universe(n)` holds every value of level `n`. `UniverseOfValues` is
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
    -- A `GenericClassifier` is the classifier of a path to a generic declaration that
    -- states no generic arguments. It holds that path, which is the one value that it
    -- classifies, and lies one level above it. Its own classifier is the universe of
    -- its level, which nothing has to store.
    --

    { class = "TypeOfModules", level = 1 },
    { class = "FuncType", level = 1, payload = "flags" },
    { class = "FuncTypeParam", level = 1, classifier = "none", payload = "passingMode" },
    { class = "TupleType", level = 1 },
    { class = "GenericClassifier", level = "computed", classifier = "derived" },

    --
    -- Propositions
    --
    -- A `ConformanceProposition` says that a type conforms to an interface. It holds
    -- the reference to the interface, and then the type.
    --

    { class = "ConformanceProposition", level = 1 },

    --
    -- Paths
    --
    -- A path is a reference to a declaration. The payload of a `DirectDeclRef` or of a
    -- `StaticMemberRef` is the binding of the declaration, and a `StaticMemberRef` holds
    -- the path to the container of the declaration as its one operand. A
    -- `SpecializedValue` refers to what a generic declaration wraps, with an argument
    -- for each generic parameter: it holds the path to the generic declaration as its
    -- first operand, and then the arguments, in the order of the parameters. A
    -- `DynamicMemberRef` refers to a requirement of an interface as a type that
    -- conforms to the interface provides it: its payload is the binding of the
    -- requirement, and its one operand is the witness that the type conforms. That
    -- witness is one of two sorts. In most references it is an abstract witness: a
    -- path to a witness parameter, or the `DynamicMemberRef` of a conformance
    -- requirement through an abstract witness. In an implied witness, which refers to
    -- the conformance requirement of a base of an interface, it is a path to a stated
    -- conformance of a nominal type, or another implied witness. The reference is
    -- *dynamic* in that the member that it stands for depends on the witness: each
    -- conforming type provides a member of its own for the requirement, whereas a
    -- `StaticMemberRef` names one declaration. The classifier of a path follows from
    -- facts about the declaration, and its level from the content class of the
    -- declaration.
    --

    { class = "Path",
        { class = "DirectDeclRef", level = "computed", classifier = "derived", payload = "binding" },
        { class = "StaticMemberRef", level = "computed", classifier = "derived", payload = "binding" },
        { class = "DynamicMemberRef", level = "computed", classifier = "derived", payload = "binding" },
        { class = "SpecializedValue", level = "computed", classifier = "derived" },
    },

    --
    -- Constants
    --

    { class = "IntValue", level = 0, payload = "integer" },
    { class = "FloatValue", level = 0, payload = "float" },
    { class = "BoolValue", level = 0, payload = "boolean" },
    { class = "StringValue", level = 0, payload = "string" },

    --
    -- Stuck calls
    --
    -- A `CallValue` is a *stuck call*: a call of one function whose result the front
    -- end does not compute, because an argument of the call is not known yet, or
    -- because the operation of the function gives no value for the arguments. In `N +
    -- 1`, for example, the value of the generic value parameter `N` is not known. It
    -- holds the type of its result as its classifier, then the path to the function,
    -- and then the arguments of the call, in the order of the parameters of the
    -- function.
    --

    { class = "CallValue", level = 0 },

    --
    -- The value that stands for an error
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

local classHierarchy = require("source/slang-remastered/front-end/hir/slang-remastered-class-hierarchy.lua")

-- Fill in the fields of the value class `class` that the entry `definition` of
-- `definitions` states, for `classHierarchy.listClasses`.
--
local function completeClass(class, definition)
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
end

local classes = classHierarchy.listClasses(
    definitions,
    { schema = "the value schema", classes = "value classes" },
    completeClass)

return { classes = classes }
