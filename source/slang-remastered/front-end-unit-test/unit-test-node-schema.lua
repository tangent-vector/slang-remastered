-- unit-test-node-schema.lua

--
-- This file holds the test cases for `../front-end/schema/node-schema.lua`, the helper
-- that reads a node schema.
--
-- The helper is Lua code that runs during the build, so its test cases are Lua code as
-- well. The file returns a list of test cases, each a table with two fields: `name`
-- says what the case tests, and `run` is a function that raises an error when the
-- helper does not do what the case expects. The text template in
-- `unit-test-node-schema.cpp` runs each case during the build, and the unit test of that
-- file reports the cases that raised an error.
--

local nodeSchema = require("source/slang-remastered/front-end/schema/node-schema.lua")

local testCases = {}

-- Add a test case to the list that this file returns.
--
local function addTestCase(name, run)
    table.insert(testCases, { name = name, run = run })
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
        error(subject .. " are {" .. actualText .. "}, and not {" .. expectedText .. "}", 2)
    end
end

-- Get the names of the classes or of the fields in `list`.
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
        Shape = NodeClass{abstract = true, fields = { {"id", Value("int")} }}
        Leaf = NodeClass{Shape, abstract = true, fields = { {"owner", Child(Shape)} }}
        Group = NodeClass{Shape, "group", fields = { {"members", ChildList(Shape)} }}
        Circle = NodeClass{Leaf, "circle", fields = { {"radius", Value("float")} }}
        Mark = NodeClass{Shape, abstract = true}
        Square = NodeClass{Leaf, "square", fields = { {"side", Value("float")} }}
        Dot = NodeClass{Mark, "dot"}
    end)
end

addTestCase("the helper lists a class before the classes that derive from it, depth first", function()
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
            local isInRange = firstTag <= tag and tag < firstTag + class.tagCount
            assert(
                isInRange == isClassOrDerivesFrom(concreteClass, class),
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

addTestCase("a class has the fields of its ancestors before its own", function()
    local schema = defineShapeClasses("Shape")
    local circle = findClass(schema, "Circle")
    local group = findClass(schema, "Group")

    expectList("the fields that `Circle` adds", getNames(circle.fields), { "radius" })
    expectList("the fields of `Circle`", getNames(circle.allFields), { "id", "owner", "radius" })

    local id, owner, radius = table.unpack(circle.allFields)
    assert(id.kind == "Value" and id.cppType == "int")
    assert(owner.kind == "Child" and owner.childClass == schema.root)
    assert(radius.kind == "Value" and radius.cppType == "float")

    local members = group.allFields[2]
    assert(members.kind == "ChildList" and members.childClass == schema.root)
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
    addTestCase("the helper rejects " .. rule, function()
        local wasAccepted, message = pcall(nodeSchema.defineNodeClasses, "Rejected", define)
        assert(not wasAccepted, "the helper accepted the schema")

        -- We search for `expectedText` as plain text, and not as a Lua pattern.
        if not string.find(message, expectedText, 1, true) then
            error("the message is \"" .. message .. "\", without \"" .. expectedText .. "\"")
        end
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

addRejectedSchema("a field with the name of a field of an ancestor",
    "`Circle` has two fields named `id`",
    function(_ENV)
        Shape = NodeClass{abstract = true, fields = { {"id", Value("int")} }}
        Circle = NodeClass{Shape, "circle", fields = { {"id", Value("int")} }}
    end)

addRejectedSchema("a field whose kind is not a call of a function of the form",
    "the kind of the field `radius` of `Circle`",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "circle", fields = { {"radius", "float"} }}
    end)

addRejectedSchema("a field whose name is not an identifier",
    "field 1 of `Circle` has no name that is an identifier",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "circle", fields = { {"the radius", Value("float")} }}
    end)

addRejectedSchema("a child field whose class is not a class of the schema",
    "`Child` takes a class of the schema",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "circle", fields = { {"owner", Child("Shape")} }}
    end)

addRejectedSchema("a specification with a key that the form does not have",
    "`Shape` has the unknown key `abstact`",
    function(_ENV)
        Shape = NodeClass{abstact = true}
    end)

addRejectedSchema("a name whose value is not a call of `NodeClass`",
    "the value of `Circle` is not a new call of `NodeClass`",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = Shape
    end)

addRejectedSchema("a class with the name of a function of the form",
    "a class cannot have the name `Child`",
    function(_ENV)
        Child = NodeClass{abstract = true}
    end)

addRejectedSchema("a schema that defines no class",
    "the schema defines no class",
    function(_ENV)
    end)

return testCases
