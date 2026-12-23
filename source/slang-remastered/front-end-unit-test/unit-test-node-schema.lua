-- unit-test-node-schema.lua

--
-- This file holds the test cases for `defineNodeClasses`, the function of
-- `../front-end/schema/slang-remastered-node-schema.lua` that defines the node classes of
-- a node schema.
--
-- The function is Lua code that the build runs, so its test cases are Lua code as well.
-- The file returns a list of test cases, which it makes with the functions of
-- `lua-test-cases.lua`, and the unit test `nodeSchema` of `unit-test-node-schema.cpp`
-- reports their outcomes.
--

local luaTestCases = require("source/slang-remastered/front-end-unit-test/lua-test-cases.lua")
local nodeSchema =
    require("source/slang-remastered/front-end/schema/slang-remastered-node-schema.lua")

local testCases = {}

-- Add a test case to the list that this file returns.
--
local function addTestCase(name, run)
    luaTestCases.addTestCase(testCases, name, run)
end

--
-- # Functions That the Test Cases Share
--

-- Raise an error unless `condition` holds.
--
-- `expectation` states what the test case expects, as a sentence without its period. The
-- message of the error is the expectation, after the word `expected` and a colon.
--
local function expect(condition, expectation)
    if not condition then
        -- The level 2 makes the position before the message that of the call of this
        -- function, which is the line of the test case that failed.
        error("expected: " .. expectation, 2)
    end
end

-- Raise an error unless the list `actualNames` holds exactly the names of the list
-- `expectedNames`, in the same order.
--
-- The function compares the two lists as texts that join the names with a comma and a
-- space, which tells any two lists of names apart, because a name holds no comma.
-- `subject` says whose names the lists hold, for the message of the error.
--
local function expectNames(subject, actualNames, expectedNames)
    local actualText = table.concat(actualNames, ", ")
    local expectedText = table.concat(expectedNames, ", ")
    if actualText ~= expectedText then
        -- The level 2 serves the purpose here that it serves in `expect`.
        local found = "; they are {" .. actualText .. "}"
        error("expected: " .. subject .. " are {" .. expectedText .. "}" .. found, 2)
    end
end

-- Get the names of the classes in the list `classes`.
--
local function getNames(classes)
    local names = {}
    for _, class in ipairs(classes) do
        table.insert(names, class.name)
    end
    return names
end

-- Get the class of `hierarchy` that has the name `name`.
--
-- Raises an error, at the position of the call, when the class hierarchy has no such
-- class.
--
local function getClass(hierarchy, name)
    for _, class in ipairs(hierarchy.classes) do
        if class.name == name then
            return class
        end
    end
    error("the class hierarchy has no class `" .. name .. "`", 2)
end

--
-- # Calls That `defineNodeClasses` Accepts
--
-- No test case loads a node schema. A test case calls `defineNodeClasses` as a schema
-- does, and reads the class hierarchy that the call returns. A test case of this section
-- defines the *shape hierarchy*, unless it needs a class hierarchy that the shape
-- hierarchy cannot stand for, and then it defines one of its own. The classes of the
-- shape hierarchy form this tree, in which each concrete class has its tag:
--
--     Shape
--         Leaf
--             Circle   0
--             Square   1
--         Group        2
--         Mark
--             Dot      3
--
-- Test cases depend on three properties of the definitions of the shape hierarchy:
--
-- - The order of the definitions differs from the depth-first order: `Group` comes
--   before the classes under `Leaf`, and `Mark` between them.
-- - `Mark` is an abstract class that has a description.
-- - The property table of `Dot` says `abstract = false`.
--

-- Define the shape hierarchy with the prefix `prefix`, and return it.
--
-- Each call defines a new class hierarchy, so a test case that needs two class
-- hierarchies calls the function twice, with two prefixes.
--
local function defineShapeHierarchy(prefix)
    return nodeSchema.defineNodeClasses(prefix, function(_ENV)
        Shape = NodeClass{abstract = true}
        Leaf = NodeClass{Shape, abstract = true}
        Group = NodeClass{Shape, "group"}
        Circle = NodeClass{Leaf, "circle"}
        Mark = NodeClass{Shape, "mark", abstract = true}
        Square = NodeClass{Leaf, "square"}
        Dot = NodeClass{Mark, "dot", abstract = false}
    end)
end

addTestCase("a class hierarchy holds its prefix and its root", function()
    local hierarchy = defineShapeHierarchy("Drawing")
    expect(hierarchy.prefix == "Drawing", "the prefix is `Drawing`")
    expect(hierarchy.root == getClass(hierarchy, "Shape"), "the root is `Shape`")
end)

addTestCase("`classes` lists the classes in depth-first order", function()
    local hierarchy = defineShapeHierarchy("Drawing")
    expectNames(
        "the classes",
        getNames(hierarchy.classes),
        { "Shape", "Leaf", "Circle", "Square", "Group", "Mark", "Dot" }
    )
end)

addTestCase("the concrete classes have consecutive tags from 0, depth first", function()
    local hierarchy = defineShapeHierarchy("Drawing")
    expectNames(
        "the concrete classes",
        getNames(hierarchy.concreteClasses),
        { "Circle", "Square", "Group", "Dot" }
    )
    for index, class in ipairs(hierarchy.concreteClasses) do
        expect(class.tag == index - 1, "the tag of `" .. class.name .. "` is " .. (index - 1))
    end
    expect(getClass(hierarchy, "Leaf").tag == nil, "the abstract class `Leaf` has no tag")
end)

-- Is `class` the class `base`, or a class that derives from `base`?
--
-- The function walks the parents of `class`, so its answer does not depend on the tags
-- that the test case below compares it with.
--
local function isClassOrDerivesFrom(class, base)
    local classOrAncestor = class
    while classOrAncestor ~= nil do
        if classOrAncestor == base then
            return true
        end
        classOrAncestor = classOrAncestor.parent
    end
    return false
end

addTestCase(
    "the tag range of a class holds the tags of the concrete classes that are the class or "
        .. "derive from it, and no other tag",
    function()
        local hierarchy = defineShapeHierarchy("Drawing")
        for _, class in ipairs(hierarchy.classes) do
            local firstTag = class.firstConcreteClass.tag
            for _, concreteClass in ipairs(hierarchy.concreteClasses) do
                local tag = concreteClass.tag
                local tagIsInRange = firstTag <= tag and tag < firstTag + class.tagCount
                local rangeShouldHoldTag = isClassOrDerivesFrom(concreteClass, class)
                local verb = rangeShouldHoldTag and "holds" or "does not hold"
                local expectationFormat = "the tag range of `%s` %s the tag of `%s`"
                expect(
                    tagIsInRange == rangeShouldHoldTag,
                    expectationFormat:format(class.name, verb, concreteClass.name)
                )
            end
        end
    end
)

addTestCase("a class holds what its definition says", function()
    local hierarchy = defineShapeHierarchy("Drawing")
    local leaf = getClass(hierarchy, "Leaf")
    local circle = getClass(hierarchy, "Circle")

    expect(leaf.isAbstract, "`Leaf` is abstract")
    expect(not circle.isAbstract, "`Circle` is concrete")
    expect(circle.parent == leaf, "the parent of `Circle` is `Leaf`")
    expect(hierarchy.root.parent == nil, "the root has no parent")
    expect(circle.description == "circle", "the description of `Circle` is `circle`")
    expect(leaf.description == nil, "`Leaf` has no description")
    expectNames("the children of `Leaf`", getNames(leaf.children), { "Circle", "Square" })

    -- An abstract class can have a description, and a property table can say that its
    -- class is concrete.
    expect(getClass(hierarchy, "Mark").description == "mark", "the description of `Mark` is `mark`")
    expect(not getClass(hierarchy, "Dot").isAbstract, "`Dot` is concrete")
end)

addTestCase("a class hierarchy can have one class, which is concrete and its root", function()
    local hierarchy = nodeSchema.defineNodeClasses("Single", function(_ENV)
        Shape = NodeClass{nil, "shape"}
    end)

    expect(#hierarchy.classes == 1, "the class hierarchy has one class")
    expect(hierarchy.classes[1] == hierarchy.root, "the one class is the root")
    expect(hierarchy.root.tag == 0, "the tag of the root is 0")
    expect(hierarchy.root.tagCount == 1, "the tag range of the root has one tag")
end)

addTestCase("a second class hierarchy has its own classes, and its own tags from 0", function()
    local first = defineShapeHierarchy("First")
    local second = defineShapeHierarchy("Second")

    expect(second.prefix == "Second", "the second prefix is `Second`")
    expect(second.root ~= first.root, "the two class hierarchies have different roots")
    expect(getClass(second, "Circle").tag == 0, "the second `Circle` has the tag 0")
    expect(#first.classes == 7, "the first class hierarchy has seven classes")
    expect(#second.classes == 7, "the second class hierarchy has seven classes")
end)

addTestCase("a description can hold a question mark that no other one follows", function()
    local hierarchy = nodeSchema.defineNodeClasses("Single", function(_ENV)
        Shape = NodeClass{nil, "why? how?"}
    end)

    expect(hierarchy.root.description == "why? how?", "the description of the root is `why? how?`")
end)

--
-- # Calls That `defineNodeClasses` Rejects
--
-- The first of the following test cases checks the whole message of a rejection. Each of
-- the others passes a prefix or definitions that break one rule of the list at the head
-- of `slang-remastered-node-schema.lua`, and looks for the rule in the message of the
-- error.
--

addTestCase("the message of a rejection is the prefix and then the rule", function()
    local isAccepted, message = pcall(nodeSchema.defineNodeClasses, "Rejected", function(_ENV) end)
    expect(not isAccepted, "`defineNodeClasses` rejects a function that defines no class")

    -- The comparison is of the whole message, so it fails for a message that has a
    -- position before the prefix.
    expect(
        message == "node schema `Rejected`: the schema defines no class",
        "the message is the prefix and the rule, and not: " .. tostring(message)
    )
end)

-- Add a test case that expects `defineNodeClasses` to reject the definitions of `define`.
--
-- `ruleBreakerPhrase` is a phrase for what breaks a rule, such as `a parent that is
-- concrete`. The name of the test case is the phrase, after the words
-- "`defineNodeClasses` rejects". `expectedText` is a text that the message of the error
-- must contain, and `define` is the function that holds the definitions.
--
local function addTestCaseForRejectedDefinitions(ruleBreakerPhrase, expectedText, define)
    local name = "`defineNodeClasses` rejects " .. ruleBreakerPhrase
    luaTestCases.addTestCaseThatExpectsError(testCases, name, expectedText, function()
        nodeSchema.defineNodeClasses("Rejected", define)
    end)
end

addTestCaseForRejectedDefinitions("a class that names its parent before the parent's definition",
    "`Shape` is not the name of a class that the schema has defined so far",
    function(_ENV)
        Circle = NodeClass{Shape, "circle"}
        Shape = NodeClass{abstract = true}
    end)

addTestCaseForRejectedDefinitions("a second definition of one class",
    "the schema defines `Circle` twice",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "circle"}
        Circle = NodeClass{Shape, "circle"}
    end)

addTestCaseForRejectedDefinitions("a first class that has a parent",
    "the first class, `Shape`, has a parent",
    function(_ENV)
        Shape = NodeClass{"Node", abstract = true}
    end)

addTestCaseForRejectedDefinitions("a later class that has no parent",
    "`Circle` has no parent, and only the first class of a schema has none",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{nil, "circle"}
    end)

addTestCaseForRejectedDefinitions("a parent that is not a class",
    "the parent of `Circle` is not a class of the schema",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{"Shape", "circle"}
    end)

addTestCaseForRejectedDefinitions("a parent that is a class of another class hierarchy",
    "the parent of `Circle` is not a class of the schema",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{defineShapeHierarchy("Another").root, "circle"}
    end)

addTestCaseForRejectedDefinitions("a parent that is concrete",
    "the parent of `Dot`, `Circle`, is not abstract",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "circle"}
        Dot = NodeClass{Circle, "dot"}
    end)

addTestCaseForRejectedDefinitions("a concrete class that has no description",
    "the concrete class `Circle` has no description",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape}
    end)

addTestCaseForRejectedDefinitions("an abstract class that no concrete class derives from",
    "no concrete class derives from the abstract class `Mark`",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "circle"}
        Mark = NodeClass{Shape, abstract = true}
    end)

addTestCaseForRejectedDefinitions("a description that is not a string",
    "the description of `Mark` is not a string",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Mark = NodeClass{Shape, Shape, abstract = true}
    end)

addTestCaseForRejectedDefinitions("a description that is empty",
    "the description of `Circle` is empty",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, ""}
    end)

addTestCaseForRejectedDefinitions("a description with a character outside printable ASCII",
    "the description of `Circle` has a character outside printable ASCII",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "a\tcircle"}
    end)

addTestCaseForRejectedDefinitions("a description with a quotation mark",
    "the description of `Circle` has a quotation mark or a backslash",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, 'a "round" shape'}
    end)

addTestCaseForRejectedDefinitions("a description with a backslash",
    "the description of `Circle` has a quotation mark or a backslash",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "a\\circle"}
    end)

addTestCaseForRejectedDefinitions("a description with two question marks in a row",
    "the description of `Circle` has two question marks in a row",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "a circle??"}
    end)

addTestCaseForRejectedDefinitions("a value of `abstract` that is neither `true` nor `false`",
    "`abstract` of `Leaf` is neither `true` nor `false`",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Leaf = NodeClass{Shape, "leaf", abstract = 1}
    end)

addTestCaseForRejectedDefinitions("a call of `NodeClass` that passes no table",
    "`NodeClass` takes a table",
    function(_ENV)
        Shape = NodeClass("shape")
    end)

addTestCaseForRejectedDefinitions("a property table with a key that the form does not have",
    "`Shape` has the unknown key `abstact`",
    function(_ENV)
        Shape = NodeClass{abstact = true}
    end)

addTestCaseForRejectedDefinitions("a property table with a third positional entry",
    "`Circle` has the unknown key `3`",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = NodeClass{Shape, "circle", "round"}
    end)

addTestCaseForRejectedDefinitions("a name whose value is not a new call of `NodeClass`",
    "the value of `Circle` is not a new call of `NodeClass`",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        Circle = Shape
    end)

addTestCaseForRejectedDefinitions("a class that has the name `NodeClass`",
    "a class cannot have the name `NodeClass`",
    function(_ENV)
        NodeClass = NodeClass{abstract = true}
    end)

addTestCaseForRejectedDefinitions("a call of `NodeClass` whose result goes to a local variable",
    "does not assign the result to a name, or assigns it to a local variable",
    function(_ENV)
        Shape = NodeClass{abstract = true}
        local Circle = NodeClass{Shape, "circle"}
        Square = NodeClass{Shape, "square"}
    end)

addTestCaseForRejectedDefinitions("a function that defines no class",
    "the schema defines no class",
    function(_ENV)
    end)

for _, prefix in ipairs({ "a prefix", "1Shape", "", false }) do
    local nameFormat = "`defineNodeClasses` rejects the prefix %q, which is not an identifier"
    luaTestCases.addTestCaseThatExpectsError(
        testCases,
        nameFormat:format(prefix),
        "node schema: the prefix `" .. tostring(prefix) .. "` is not an identifier",
        function()
            nodeSchema.defineNodeClasses(prefix, function(_ENV) end)
        end
    )
end

return testCases
