-- lua-test-cases.lua

--
-- This file lets a unit test of the front end test Lua code that the build runs. A unit test is
-- a C++ function that the macro `SLANG_UNIT_TEST` of `unit-test/slang-unit-test.h` defines.
--
-- The build runs such code when it evaluates a text template, so the test cases of the
-- code are Lua code that a text template of a unit test runs. `../front-end/front-end.md`
-- defines a text template, and says how a build step runs `slang-fiddle`, the tool that
-- evaluates the text templates of a directory.
--
-- A _test case_ is a table with two fields: `name` says what the test case tests, and `run` is
-- a function that raises an error when the code under test does not do what the test case
-- expects. The _outcome_ of a test case is a table with two fields as well:
-- `testCaseName` is the name of the test case, and `failure` is nil when the test case raised
-- no error, and otherwise a string that holds the message of the error, and then a
-- traceback.
--
-- Testing Lua code takes three things, which `../slang-remastered.md` shows together in
-- an example, under "Test Cases That Are Lua Code":
--
-- - A Lua file makes a list of test cases with `addTestCase` and
--   `addTestCaseThatExpectsError`, and returns the list.
-- - A text template passes the list to `runTestCases`, and passes the outcomes that
--   `runTestCases` returns to `getOutcomeInitializers`, which returns the C++ code that
--   the template generates.
-- - A unit test reports the outcomes with a function of `lua-test-cases.h`.
--
-- A test case that fails does not fail the build step that runs it. If it did, the step
-- would stop at the first test case that failed, and the build would not link the
-- executable of the unit tests, so that no other unit test could run. The outcome of each
-- test case therefore reaches the executable as C++ code, and the executable reports a
-- test case that failed among the results of its unit tests. An error outside the
-- function of a test case, such as an error that a Lua file raises while it makes its
-- list, still fails the step.
--
-- `slang-fiddle` evaluates every text template of a build step in one Lua state, and
-- `require` loads a Lua file into that state once. The function of a test case must
-- therefore leave each global variable, and each table of a Lua file that `require` has
-- loaded, as it found it: the test cases after it, and the other text templates of the
-- step, would see a change. Nothing checks that the function does.
--

local luaTestCases = {}

-- Add a test case to the list `testCases`.
--
-- `name` is a string that says what the test case tests, and `run` is the function that the
-- test case runs. Nothing requires the test cases of a list to have different names, but a
-- unit test reports a test case that failed by its name alone.
--
function luaTestCases.addTestCase(testCases, name, run)
    table.insert(testCases, { name = name, run = run })
end

-- Add a test case that expects the function `run` to raise an error.
--
-- The test case fails when `run` returns, and when the message of the error that `run`
-- raises does not contain the string `expectedText`. The message is the value of the
-- error as a string, and the test case searches it for `expectedText` as plain text, and not
-- as a Lua pattern.
--
function luaTestCases.addTestCaseThatExpectsError(testCases, name, expectedText, run)
    luaTestCases.addTestCase(testCases, name, function()
        local runReturned, errorValue = pcall(run)
        if runReturned then
            -- This error and the one below have the level 0, which keeps `error` from
            -- putting the position of its call before the message. The position would
            -- be a line of this file, which says nothing about the test case.
            error("the function raised no error", 0)
        end

        -- An error can have any Lua value, and `string.find` rejects a value such as a table.
        local message = tostring(errorValue)

        -- The fourth argument makes `string.find` search for `expectedText` as plain
        -- text. The expected text is a part of a message, and a message can hold
        -- characters that are special in a Lua pattern.
        if not string.find(message, expectedText, 1, true) then
            error('the message is "' .. message .. '", without "' .. expectedText .. '"', 0)
        end
    end)
end

-- Get the failure for an error with the value `errorValue`, as the message handler of
-- `xpcall`: the value as a string, and then a traceback of the call that raised the error.
--
local function getFailureForErrorValue(errorValue)
    -- An error can have any Lua value, and `debug.traceback` returns a value such as a
    -- table as it is, without a traceback. The level 2 makes the traceback begin at the
    -- function that raised the error, such as `error` or `assert`, and not at this function.
    return debug.traceback(tostring(errorValue), 2)
end

-- Run each test case of the list `testCases`, and get the list of their outcomes, in the
-- order of the test cases.
--
-- A test case that raises an error does not make this function raise one. `testCases`
-- must hold at least one test case: the function raises an error for an empty list, and
-- that error fails the build step that evaluates the text template.
--
function luaTestCases.runTestCases(testCases)
    -- A unit test that reported no outcome would pass without testing anything.
    assert(#testCases > 0, "a list of test cases must hold a test case")

    local outcomes = {}
    for _, testCase in ipairs(testCases) do
        local outcome = { testCaseName = testCase.name }

        -- We ask for a traceback because the message of a failed `assert` does not say
        -- where in the Lua code the assertion is.
        local testCasePassed, failure = xpcall(testCase.run, getFailureForErrorValue)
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
-- Among MSVC, GCC and Clang, which compile the project, MSVC has the lowest limit on the
-- length of a string literal: it reports error C2026 for a literal whose string has more
-- than about 16380 bytes. The limit counts the bytes of the string, and not the
-- characters of the literal, so the escape sequences that `getStringLiteral` writes do
-- not count against it. 4000 bytes hold the message and the traceback of an ordinary
-- failure, and a literal of 4000 escape sequences, which has 16000 characters, would be
-- below the limit even if a compiler counted the characters.
--
local MAX_FAILURE_LENGTH = 4000

-- Can `textByte`, which is a string of one byte, stand in a C++ string literal as it
-- is?
--
local function canStandUnescapedInStringLiteral(textByte)
    -- A byte that is not a printable ASCII character is a control character, such as a
    -- line feed, which would end the line of the literal, or a part of a character
    -- whose meaning depends on the encoding that a compiler reads the file in.
    if not textByte:match("^[ -~]$") then
        return false
    end

    -- A quotation mark would end the literal.
    if textByte == '"' then
        return false
    end

    -- A backslash would begin an escape sequence.
    if textByte == "\\" then
        return false
    end

    -- Two question marks and a third character can form a trigraph, which C++ had
    -- before C++17. The project compiles C++20, in which a compiler does not replace a
    -- trigraph, but GCC and Clang warn about one that they leave as it is, and a build
    -- that treats warnings as errors then fails.
    if textByte == "?" then
        return false
    end

    return true
end

-- Get the characters that stand for `textByte`, which is a string of one byte, in a
-- C++ string literal.
--
local function getStringLiteralCharacters(textByte)
    if canStandUnescapedInStringLiteral(textByte) then
        return textByte
    end

    -- We write an octal escape sequence with all of its three digits, because such a
    -- sequence ends after its third digit. A digit that follows the byte in the text
    -- therefore cannot become a part of the sequence, as it could after a shorter octal
    -- sequence, or after a hexadecimal one, which has no greatest length.
    return string.format("\\%03o", textByte:byte())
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
-- `outcomes`, which `runTestCases` returned, in the order of the list.
--
-- The code is a sequence of initializers with a comma after each, so a text template
-- puts it between the braces of the definition of an array of `LuaTestCaseOutcome`.
--
-- The initializer of an outcome holds the first `MAX_FAILURE_LENGTH` bytes of the
-- failure, so it holds only a part of a long traceback, and none after a long message.
-- The cut can divide a character of several bytes, of which the string then holds a part.
-- The initializer holds the whole name of the test case, so a name beyond a compiler's
-- limit on a string literal fails the compilation. A byte of value 0 in a name or a
-- failure ends the string that the C++ code reads.
--
function luaTestCases.getOutcomeInitializers(outcomes)
    local initializers = {}
    for _, outcome in ipairs(outcomes) do
        local failureInitializer = "nullptr"
        if outcome.failure ~= nil then
            failureInitializer = getStringLiteral(outcome.failure:sub(1, MAX_FAILURE_LENGTH))
        end

        -- Each initializer names the two fields, so that a compiler rejects the code when
        -- `LuaTestCaseOutcome` no longer has a field of that name or has the two in another order.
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
