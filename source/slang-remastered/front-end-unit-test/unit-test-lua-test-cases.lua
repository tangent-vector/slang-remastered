-- unit-test-lua-test-cases.lua

--
-- This file holds the test cases with which `unit-test-lua-test-cases.cpp` tests
-- `lua-test-cases.lua`. The unit test `luaTestCaseOutcomes` of that file finds the
-- outcome of each case by the name of the case, and the name says whether the case
-- passes or fails.
--

local luaTestCases = require("source/slang-remastered/front-end-unit-test/lua-test-cases.lua")

local testCases = {}

luaTestCases.addTestCase(testCases, "a case that raises no error", function() end)

luaTestCases.addTestCaseThatExpectsError(
    testCases,
    "a case that expects the error that its function raises",
    "the expected text",
    function()
        error("an error with the expected text")
    end
)

-- As a Lua pattern, the expected text of this case would not match the message.
luaTestCases.addTestCaseThatExpectsError(
    testCases,
    "a case that expects a text with the special characters of a Lua pattern",
    "100% of [the] text.",
    function()
        error("an error with 100% of [the] text.")
    end
)

luaTestCases.addTestCaseThatExpectsError(
    testCases,
    "a case that expects an error whose value is not a string",
    "table:",
    function()
        error({})
    end
)

luaTestCases.addTestCaseThatExpectsError(
    testCases,
    "a case that expects an error for a list without a test case",
    "a list of test cases must hold a test case",
    function()
        luaTestCases.runTestCases({})
    end
)

luaTestCases.addTestCase(testCases, 'a case that raises an error, with a "quoted" name', function()
    error("the error of the failing case")
end)

luaTestCases.addTestCaseThatExpectsError(
    testCases,
    "a case that expects an error from a function that raises none",
    "the expected text",
    function() end
)

luaTestCases.addTestCaseThatExpectsError(
    testCases,
    "a case that expects another error than its function raises",
    "the expected text",
    function()
        error("another error")
    end
)

luaTestCases.addTestCase(
    testCases,
    "a case that raises an error whose value is not a string",
    function()
        error({})
    end
)

-- The digit after the tab would become a part of an escape sequence that had fewer than
-- three digits.
luaTestCases.addTestCase(testCases, "a case whose error holds characters to escape", function()
    error("a carriage return \r, a backslash \\, a tab before a digit \t7, and a trigraph ??/")
end)

-- Every byte of the message needs an escape sequence, so the string literal of the
-- failure is about as long as `lua-test-cases.lua` lets one get.
luaTestCases.addTestCase(testCases, "a case whose error is longer than an outcome holds", function()
    error(string.rep("\r", 10000))
end)

return testCases
