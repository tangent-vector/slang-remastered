-- unit-test-lua-test-cases.lua

--
-- This file holds the test cases with which `unit-test-lua-test-cases.cpp` tests
-- `lua-test-cases.lua`. The unit test `luaTestCaseOutcomes` of that file finds each outcome by
-- name, and checks which test cases pass and which fail on purpose. The build writes each failure
-- into a generated file, and compiles `unit-test-lua-test-cases.cpp` again whenever the generated
-- file changes. A test case that fails on purpose therefore raises a value whose string is the
-- same in every run of the build step: `true`, and not a table, whose string holds an address.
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

-- As a Lua pattern, the expected text of this test case would not match the message.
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
    "true",
    function()
        error(true)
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
        error(true)
    end
)

-- The digit after the tab would join an escape sequence that had fewer than three digits.
-- The accented e is two bytes in UTF-8, and the escape sequence of each must give its byte back.
luaTestCases.addTestCase(testCases, "a case whose error holds characters to escape", function()
    error("carriage return \r, backslash \\, tab then digit \t7, trigraph ??/, accented e \xC3\xA9")
end)

-- Each carriage return of the message needs an escape sequence, so the string literal of the
-- failure is nearly as long as `lua-test-cases.lua` lets one get, and the build compiles it.
luaTestCases.addTestCase(testCases, "a case whose error is longer than an outcome holds", function()
    error(string.rep("\r", 10000))
end)

return testCases
