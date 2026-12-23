-- unit-test-node-schema.lua

--
-- This file holds the test cases for `../front-end/schema/node-schema.lua`, the helper
-- that reads a node schema.
--
-- The helper is Lua code that the build runs, so its test cases are Lua code as well.
-- The file returns a list of test cases, which it makes with the functions of
-- `lua-test-cases.lua`, and the unit test `nodeSchema` of `unit-test-node-schema.cpp`
-- reports their outcomes.
--

local luaTestCases = require("source/slang-remastered/front-end-unit-test/lua-test-cases.lua")
local nodeSchema = require("source/slang-remastered/front-end/schema/node-schema.lua")

local testCases = {}

-- Add a test case to the list that this file returns.
--
local function addTestCase(name, run)
    luaTestCases.addTestCase(testCases, name, run)
end

--
-- # What a Test Case Compares
--

-- Raise an error unless the list `actual` holds exactly the values of the list
-- `expected`, in the same order.
--
-- `subject` says what the lists hold, for the message of the error.
--
local function expectList(subject, actual, expected)
    local actualText = table.concat(actual, ", ")
    local expectedText = table.concat(expected, ", ")
    if actualText ~= expectedText then
        -- The level 2 makes the position before the message that of the call of this
        -- function, which is the line of the test case that failed.
        error(subject .. " are {" .. actualText .. "}, and not {" .. expectedText .. "}", 2)
    end
end

-- Get the names of the classes in `list`.
--
local function getNames(list)
    local names = {}
    for _, item in ipairs(list) do
        table.insert(names, item.name)
    end
    return names
end

-- Get the class of `schema` that has the name `name`.
--
-- Raises an error, at the position of the call, when the schema has no such class.
--
local function findClass(schema, name)
    for _, class in ipairs(schema.classes) do
        if class.name == name then
            return class
        end
    end
    error("the schema has no class `" .. name .. "`", 2)
end

--
-- # A Schema That the Helper Accepts
--
-- The following schema is the subject of the test cases that read what the helper
-- computes. Its classes form this tree, in which each concrete class has its tag:
--
--     Shape
--         Leaf
--             Circle   0
--             Square   1
--         Group        2
--         Mark
--             Dot      3
--
-- The schema defines `Group` before the classes under `Leaf`, and `Mark` between them,
-- so that the order of the definitions differs from the depth-first order.
--

local function defineShapeClasses(prefix)
    return nodeSchema.defineNodeClasses(prefix, function(_ENV)
        Shape = NodeClass{abstract = true}
        Leaf = NodeClass{Shape, abstract = true}
        Group = NodeClass{Shape, "group"}
        Circle = NodeClass{Leaf, "circle"}
        Mark = NodeClass{Shape, abstract = true}
        Square = NodeClass{Leaf, "square"}
        Dot = NodeClass{Mark, "dot"}
    end)
end

addTestCase("the helper lists the classes in depth-first order", function()
    local schema = defineShapeClasses("Shape")
    expectList(
        "the classes",
        getNames(schema.classes),
        { "Shape", "Leaf", "Circle", "Square", "Group", "Mark", "Dot" }
    )
    assert(schema.root == findClass(schema, "Shape"))
    assert(schema.prefix == "Shape")
end)

addTestCase("the helper gives the concrete classes consecutive tags, depth first", function()
    local schema = defineShapeClasses("Shape")
    expectList(
        "the concrete classes",
        getNames(schema.concreteClasses),
        { "Circle", "Square", "Group", "Dot" }
    )
    for index, class in ipairs(schema.concreteClasses) do
        assert(class.tag == index - 1, "the tag of `" .. class.name .. "`")
    end
    assert(findClass(schema, "Leaf").tag == nil, "an abstract class has no tag")
end)

-- Is `class` the class `base`, or a class that derives from `base`?
--
-- The function walks the parents of `class`, so its answer does not depend on the tags
-- that the test case below compares it with.
--
local function isClassOrDerivesFrom(class, base)
    while class ~= nil do
        if class == base then
            return true
        end
        class = class.parent
    end
    return false
end

addTestCase("the tag range of a class holds the tags of the concrete classes under it", function()
    local schema = defineShapeClasses("Shape")
    for _, class in ipairs(schema.classes) do
        local firstTag = class.firstConcreteClass.tag
        for _, concreteClass in ipairs(schema.concreteClasses) do
            local tag = concreteClass.tag
            local tagIsInRange = firstTag <= tag and tag < firstTag + class.tagCount
            assert(
                tagIsInRange == isClassOrDerivesFrom(concreteClass, class),
                "the tag of `" .. concreteClass.name .. "` and the range of `" .. class.name .. "`"
            )
        end
    end
end)

addTestCase("the helper records what a specification says about a class", function()
    local schema = defineShapeClasses("Shape")
    local leaf = findClass(schema, "Leaf")
    local circle = findClass(schema, "Circle")

    assert(leaf.isAbstract and not circle.isAbstract)
    assert(circle.parent == leaf and schema.root.parent == nil)
    assert(circle.description == "circle")
    expectList("the children of `Leaf`", getNames(leaf.children), { "Circle", "Square" })
end)

addTestCase("a schema can have one class, which is concrete and its root", function()
    local schema = nodeSchema.defineNodeClasses("Single", function(_ENV)
        Shape = NodeClass{nil, "shape"}
    end)

    assert(#schema.classes == 1 and schema.classes[1] == schema.root)
    assert(schema.root.tag == 0 and schema.root.tagCount == 1)
end)

addTestCase("two schemas share nothing", function()
    local first = defineShapeClasses("First")
    local second = defineShapeClasses("Second")

    assert(second.prefix == "Second")
    assert(second.root ~= first.root)
    assert(findClass(second, "Circle").tag == 0)
    assert(#first.classes == 7 and #second.classes == 7)
end)

--
-- # Schemas That the Helper Rejects
--
-- Each of the following test cases defines a schema that breaks one rule of the form of
-- a schema, and expects the helper to raise an error whose message names the rule.
--

-- Add a test case that expects the helper to reject a schema.
--
-- `rule` says which rule the schema breaks. `expectedText` is a text that the message
-- of the helper's error must contain, and `define` is the function that defines the
-- classes of the schema.
--
local function addRejectedSchema(rule, expectedText, define)
    local name = "the helper rejects " .. rule
    luaTestCases.addTestCaseThatExpectsError(testCases, name, expectedText, function()
        nodeSchema.defineNodeClasses("Rejected", define)
    end)
end

addRejectedSchema("a class that names its parent before the parent's definition",
    "uses `Shape` before it defines it",
    function(_ENV)
        Circle = NodeClass{Shape, "circle"}
        Shape = NodeClass{abstract = true}
    end)

addRejectedSchema("a class that the schema defines twice",
    "defines `Circle` twice",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "circle"}
        Circle = NodeClass{Shape, "circle"}
    end)

addRejectedSchema("a first class that has a parent",
    "the first class, `Shape`, has a parent",
    function(_ENV)
        Shape = NodeClass{"Node", abstract = true}
    end)

addRejectedSchema("a later class that has no parent",
    "the parent of `Circle` is not a class of the schema",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{nil, "circle"}
    end)

addRejectedSchema("a parent that is concrete",
    "the parent of `Dot`, `Circle`, is not abstract",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "circle"}
        Dot = NodeClass{Circle, "dot"}
    end)

addRejectedSchema("a concrete class that has no description",
    "the concrete class `Circle` has no description",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape}
    end)

addRejectedSchema("an abstract class that no concrete class derives from",
    "no concrete class derives from the abstract class `Mark`",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "circle"}
        Mark = NodeClass{Shape, abstract = true}
    end)

addRejectedSchema("a call of `NodeClass` that passes no table",
    "`NodeClass` takes a table",
    function(_ENV)
        Shape = NodeClass("shape")
    end)

addRejectedSchema("a specification with a key that the form does not have",
    "`Shape` has the unknown key `abstact`",
    function(_ENV)
        Shape = NodeClass{abstact = true}
    end)

addRejectedSchema("a specification with a third positional entry",
    "`Circle` has the unknown key `3`",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "circle", "round"}
    end)

addRejectedSchema("a name whose value is not a call of `NodeClass`",
    "the value of `Circle` is not a new call of `NodeClass`",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = Shape
    end)

addRejectedSchema("a class with the name of the function of the form",
    "a class cannot have the name `NodeClass`",
    function(_ENV)
        NodeClass = NodeClass{abstract = true}
    end)

addRejectedSchema("a call of `NodeClass` whose result the schema assigns to no name",
    "the schema calls `NodeClass` without assigning the result to a name",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        local Circle = NodeClass{Shape, "circle"}
        Square = NodeClass{Shape, "square"}
    end)

addRejectedSchema("a schema that defines no class",
    "the schema defines no class",
    function(_ENV)
    end)

luaTestCases.addTestCaseThatExpectsError(
    testCases,
    "the helper rejects a prefix that is not an identifier",
    "the prefix of a node schema must be an identifier",
    function()
        nodeSchema.defineNodeClasses("a prefix", function(_ENV) end)
    end
)

return testCases
