-- lua-test-cases.lua

--
-- This file lets a unit test of the front end test Lua code that the build runs.
--
-- The build runs such code when it evaluates a text template, so the test cases of the
-- code are Lua code that a text template of a unit test runs. A _test case_ is a table
-- with two fields: `name` says what the case tests, and `run` is a function that raises
-- an error when the code under test does not do what the case expects.
--
-- A unit test of Lua code has three parts, which `slang-remastered.md` shows together in
-- an example, under "Test Cases That Are Lua Code":
--
-- - A Lua file makes a list of test cases with `addTestCase` and
--   `addTestCaseThatExpectsError`, and returns the list.
-- - A text template passes the list to `runTestCases`, and the outcomes that it gets to
--   `getOutcomeInitializers`, which gets the C++ code that the template generates.
-- - The unit test reports the outcomes with a function of `lua-test-cases.h`.
--
-- A test case that fails does not fail the build step that runs it. If it did, the step
-- would stop at the first test case that failed, and the build would not link the
-- executable of the unit tests, so that no other unit test could run. The outcome of each
-- test case therefore reaches the executable as C++ code, and the executable reports a
-- test case that failed among the results of its unit tests.
--
-- `slang-fiddle` evaluates every text template of a build step in one Lua state, and
-- `require` loads a Lua file into that state once. The function of a test case therefore
-- leaves each global variable, and each table of a Lua file that it loads, as it found
-- it: the test cases after it, and the other text templates of the step, would see a
-- change.
--

local luaTestCases = {}

-- Add a test case to the list `testCases`.
--
-- `name` says what the case tests, and `run` is the function that the case runs.
--
function luaTestCases.addTestCase(testCases, name, run)
    table.insert(testCases, { name = name, run = run })
end

-- Add a test case that expects the function `run` to raise an error.
--
-- The case fails when `run` returns, and when the message of the error that `run`
-- raises does not contain `expectedText`. The case searches the message for
-- `expectedText` as plain text, and not as a Lua pattern.
--
function luaTestCases.addTestCaseThatExpectsError(testCases, name, expectedText, run)
    luaTestCases.addTestCase(testCases, name, function()
        -- Each of the two errors that this function raises has the level 0, which keeps
        -- `error` from putting the position of its call before the message. The position
        -- would be a line of this file, which says nothing about the test case.
        local runReturned, errorValue = pcall(run)
        if runReturned then
            error("the function raised no error", 0)
        end

        -- An error can have any Lua value, and `string.find` accepts only a string.
        local message = tostring(errorValue)

        -- The fourth argument makes `string.find` search for `expectedText` as plain
        -- text. The expected text is a part of a message, and a message can hold
        -- characters that are special in a Lua pattern.
        if not string.find(message, expectedText, 1, true) then
            error('the message is "' .. message .. '", without "' .. expectedText .. '"', 0)
        end
    end)
end

-- Get the failure of a test case that raised an error with the value `errorValue`: the
-- value as a string, and then a traceback.
--
local function getFailure(errorValue)
    -- An error can have any Lua value, and `debug.traceback` adds a traceback only to a
    -- string. The level 2 makes the traceback begin at the function that raised the
    -- error, and not at this function.
    return debug.traceback(tostring(errorValue), 2)
end

-- Run each test case of the list `testCases`, and get the list of their outcomes, in the
-- order of the test cases.
--
-- An _outcome_ is a table with two fields: `testCaseName` is the name of the test case,
-- and `failure` is nil for a test case that raised no error. For a test case that raised
-- an error, `failure` is a string: the message of the error, and then a traceback.
--
-- A test case that raises an error does not make this function raise one. `testCases`
-- must hold at least one test case: the function raises an error for an empty list, and
-- that error fails the build step that evaluates the text template.
--
function luaTestCases.runTestCases(testCases)
    -- A unit test that ran no test case would pass without testing anything.
    assert(#testCases > 0, "a list of test cases must hold a test case")

    local outcomes = {}
    for _, testCase in ipairs(testCases) do
        local outcome = { testCaseName = testCase.name }

        -- We ask for a traceback because the message of a failed `assert` does not say
        -- where in the Lua code the assertion is.
        local testCasePassed, failure = xpcall(testCase.run, getFailure)
        if not testCasePassed then
            outcome.failure = failure
        end
        table.insert(outcomes, outcome)
    end
    return outcomes
end

-- The greatest number of bytes of a failure that `getOutcomeInitializers` writes into
-- a string literal.
--
-- Among the project's compilers, MSVC has the lowest limit on the length of a string
-- literal: it reports error C2026 for a literal whose string has more than about 16380
-- bytes. The limit counts the bytes of the string, and not the characters of the
-- literal, so the escape sequences that `getStringLiteral` writes do not count against
-- it. 4000 bytes are well below the limit, and they hold the message and the traceback
-- of an ordinary failure.
--
local MAX_FAILURE_LENGTH = 4000

-- Can `character`, which is a string of one byte, stand in a C++ string literal as it
-- is?
--
local function canStandUnescapedInStringLiteral(character)
    -- A byte that is not a printable ASCII character is a control character, such as a
    -- line feed, which would end the line of the literal, or a part of a character
    -- whose meaning depends on the encoding that a compiler reads the file in.
    if not character:match("^[ -~]$") then
        return false
    end

    -- A quotation mark would end the literal.
    if character == '"' then
        return false
    end

    -- A backslash would begin an escape sequence.
    if character == "\\" then
        return false
    end

    -- Two question marks and a third character can form a trigraph, which C++ had
    -- before C++17. The project compiles C++20, in which a compiler does not replace a
    -- trigraph, but GCC and Clang warn about one that they leave as it is, and a build
    -- that treats warnings as errors then fails.
    if character == "?" then
        return false
    end

    return true
end

-- Get the characters that stand for `character`, which is a string of one byte, in a
-- C++ string literal.
--
local function getStringLiteralCharacters(character)
    if canStandUnescapedInStringLiteral(character) then
        return character
    end

    -- We write an octal escape sequence with all of its three digits, because such a
    -- sequence ends after its third digit. A digit that follows the byte in the text
    -- therefore cannot become a part of the sequence, as it could after a shorter octal
    -- sequence, or after a hexadecimal one, which has no greatest length.
    return string.format("\\%03o", character:byte())
end

-- Get the C++ string literal for `text`.
--
-- The literal holds an octal escape sequence for each byte of `text` that cannot stand
-- in a string literal as it is.
--
local function getStringLiteral(text)
    local characters = text:gsub(".", getStringLiteralCharacters)
    return '"' .. characters .. '"'
end

-- Get the C++ code that initializes one `LuaTestCaseOutcome` for each outcome of the list
-- `outcomes`, in the order of the list.
--
-- The code is a sequence of initializers with a comma after each, so a text template
-- puts it between the braces of the definition of an array of `LuaTestCaseOutcome`.
--
-- The initializer of an outcome holds the first `MAX_FAILURE_LENGTH` bytes of the
-- failure, so it holds only a part of a long traceback, and none after a long message.
--
function luaTestCases.getOutcomeInitializers(outcomes)
    local initializers = {}
    for _, outcome in ipairs(outcomes) do
        local failureInitializer = "nullptr"
        if outcome.failure ~= nil then
            failureInitializer = getStringLiteral(outcome.failure:sub(1, MAX_FAILURE_LENGTH))
        end

        -- Each initializer names the two fields, so that a compiler rejects the code
        -- when it no longer agrees with the fields of `LuaTestCaseOutcome`.
        local initializer = string.format(
            "{.testCaseName = %s, .failure = %s},",
            getStringLiteral(outcome.testCaseName),
            failureInitializer
        )
        table.insert(initializers, initializer)
    end
    return table.concat(initializers, "\n")
end

return luaTestCases
