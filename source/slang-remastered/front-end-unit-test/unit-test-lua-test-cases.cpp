// unit-test-lua-test-cases.cpp

//
// This file tests `lua-test-cases.lua` and `lua-test-cases.h`, with which a text
// template of a unit test runs test cases that are Lua code, and the unit test reports
// their outcomes.
//
// Some of the test cases of `unit-test-lua-test-cases.lua` fail on purpose. The unit
// test `luaTestCaseOutcomes` therefore does not report their outcomes as results of its
// own: it reads the outcomes that a text template generates for them, and finds each
// one by the name that the Lua file gives its test case. The unit test
// `luaTestCaseOutcomeReport` defines outcomes by hand, reports them to a
// `RecordingTestReporter`, and checks what that reporter receives.
//

#include "core/slang-string.h"
#include "slang-remastered/front-end-unit-test/lua-test-cases.h"

#include <string.h>

namespace
{

// The template below runs the test cases of `unit-test-lua-test-cases.lua`, and
// generates one element of this array for each test case. `../front-end/front-end.md`
// describes text templates.
//
const LuaTestCaseOutcome kTestCaseOutcomes[] = {
#if 0 // FIDDLE TEMPLATE:
% local luaTestCases = require("source/slang-remastered/front-end-unit-test/lua-test-cases.lua")
% local testCases =
%     require("source/slang-remastered/front-end-unit-test/unit-test-lua-test-cases.lua")
$(luaTestCases.getOutcomeInitializers(luaTestCases.runTestCases(testCases)))
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end-unit-test/unit-test-lua-test-cases.cpp.fiddle"
#endif // FIDDLE END
};

/// Find the outcome in `kTestCaseOutcomes` of the test case with the name `testCaseName`.
///
/// Returns null when no outcome has that name.
///
const LuaTestCaseOutcome* findOutcome(const char* testCaseName)
{
    for (const LuaTestCaseOutcome& outcome : kTestCaseOutcomes)
    {
        if (strcmp(outcome.testCaseName, testCaseName) == 0)
            return &outcome;
    }
    return nullptr;
}

/// Did the test case with the name `testCaseName` pass?
///
/// The answer is no when no outcome has that name, so that a check that expects a test
/// case without an outcome to pass fails.
///
bool didTestCasePass(const char* testCaseName)
{
    const LuaTestCaseOutcome* outcome = findOutcome(testCaseName);
    if (outcome == nullptr)
        return false;
    return outcome->failure == nullptr;
}

/// Get the failure of the test case with the name `testCaseName`.
///
/// Returns the empty string for a test case that passed, and when no outcome has that
/// name, so that a check that expects a text in the failure of such a test case fails.
///
const char* getFailure(const char* testCaseName)
{
    const LuaTestCaseOutcome* outcome = findOutcome(testCaseName);
    if (outcome == nullptr)
        return "";
    if (outcome->failure == nullptr)
        return "";
    return outcome->failure;
}

/// Does the failure of the test case with the name `testCaseName` contain `text`?
///
bool doesFailureContain(const char* testCaseName, const char* text)
{
    return strstr(getFailure(testCaseName), text) != nullptr;
}

/// A test reporter that records the calls that it receives.
///
/// A unit test compares `calls` with the calls that it expects, so the reporter adds a
/// line to `calls` for every call that it receives.
///
struct RecordingTestReporter : ITestReporter
{
    /// One line for each call that the reporter received, in the order of the calls.
    ///
    /// The line of a call to `addResult` is `pass`, `fail` or `another result`. The line of
    /// a call to `message` is `failure message: ` or `another message: `, and then the text
    /// of the message. The line of a call to any other function is `another call`.
    ///
    Slang::StringBuilder calls;

    /// Record a call to a function of `ITestReporter` other than `addResult` and `message`.
    ///
    void recordAnotherCall() { calls << "another call\n"; }

    virtual SLANG_NO_THROW void SLANG_MCALL addResult(TestResult result) override
    {
        switch (result)
        {
        case TestResult::Pass:
            calls << "pass\n";
            break;
        case TestResult::Fail:
            calls << "fail\n";
            break;
        default:
            calls << "another result\n";
            break;
        }
    }

    virtual SLANG_NO_THROW void SLANG_MCALL message(TestMessageType type, const char* text) override
    {
        if (type == TestMessageType::TestFailure)
            calls << "failure message: ";
        else
            calls << "another message: ";
        calls << text << "\n";
    }

    virtual SLANG_NO_THROW void SLANG_MCALL startTest(const char*) override { recordAnotherCall(); }
    virtual SLANG_NO_THROW void SLANG_MCALL
    addResultWithLocation(TestResult, const char*, const char*, int) override
    {
        recordAnotherCall();
    }
    virtual SLANG_NO_THROW void SLANG_MCALL
    addResultWithLocation(bool, const char*, const char*, int) override
    {
        recordAnotherCall();
    }
    virtual SLANG_NO_THROW void SLANG_MCALL addExecutionTime(double) override
    {
        recordAnotherCall();
    }
    virtual SLANG_NO_THROW void SLANG_MCALL endTest() override { recordAnotherCall(); }
};

} // namespace

SLANG_UNIT_TEST(luaTestCaseOutcomes, NoRenderApi)
{
    // The list has eleven test cases, and each has one outcome. The outcomes are in the
    // order of the test cases: the first and the last outcome are those of the first and
    // the last test case.
    //
    const char* longErrorName = "a case whose error is longer than an outcome holds";
    const SlangSSizeT outcomeCount = SLANG_COUNT_OF(kTestCaseOutcomes);
    SLANG_CHECK(outcomeCount == 11);
    SLANG_CHECK(strcmp(kTestCaseOutcomes[0].testCaseName, "a case that raises no error") == 0);
    SLANG_CHECK(strcmp(kTestCaseOutcomes[outcomeCount - 1].testCaseName, longErrorName) == 0);

    // A test case passes when its function raises no error. A test case that expects an
    // error passes when its function raises an error with the expected text. Such a test case
    // searches for the text as plain text, and it accepts an error whose value is not a
    // string.
    //
    SLANG_CHECK(didTestCasePass("a case that raises no error"));
    SLANG_CHECK(didTestCasePass("a case that expects the error that its function raises"));
    SLANG_CHECK(
        didTestCasePass("a case that expects a text with the special characters of a Lua pattern"));
    SLANG_CHECK(didTestCasePass("a case that expects an error whose value is not a string"));

    // `runTestCases` raises an error for a list without a test case.
    //
    SLANG_CHECK(didTestCasePass("a case that expects an error for a list without a test case"));

    // The failure of a test case that raises an error holds the message of the error,
    // and then a traceback. The checks find the outcome by a name with quotation marks,
    // which the generated string literal therefore keeps.
    //
    const char* quotedName = "a case that raises an error, with a \"quoted\" name";
    SLANG_CHECK(doesFailureContain(quotedName, "the error of the failing case"));
    SLANG_CHECK(doesFailureContain(quotedName, "stack traceback:"));

    // A test case that expects an error fails when its function raises no error, and
    // when its function raises an error without the expected text. The failure says
    // what happened instead, in the words of `addTestCaseThatExpectsError`.
    //
    SLANG_CHECK(doesFailureContain(
        "a case that expects an error from a function that raises none",
        "the function raised no error"));
    SLANG_CHECK(doesFailureContain(
        "a case that expects another error than its function raises",
        "another error\", without \"the expected text\""));

    // The failure of a test case that raises a value that is not a string holds that
    // value as a string, and the traceback directly after it.
    //
    const char* booleanErrorName = "a case that raises an error whose value is not a string";
    SLANG_CHECK(doesFailureContain(booleanErrorName, "true\nstack traceback:"));

    // A failure holds each character of a message that a string literal cannot hold as
    // it is. The expected text writes one question mark as an escape sequence, because
    // GCC and Clang warn about a trigraph in a string literal of this file as well.
    //
    const char* expectedText =
        "carriage return \r, backslash \\, tab then digit \t7, trigraph ?\?/, accented e \xC3\xA9";
    SLANG_CHECK(doesFailureContain("a case whose error holds characters to escape", expectedText));

    // The message of the test case `longErrorName` has 10000 carriage returns. Its failure
    // holds some of them, and it has the 4000 bytes that `MAX_FAILURE_LENGTH` of
    // `lua-test-cases.lua` allows.
    //
    SLANG_CHECK(doesFailureContain(longErrorName, "\r\r\r\r"));
    SLANG_CHECK(strlen(getFailure(longErrorName)) == 4000);
}

SLANG_UNIT_TEST(luaTestCaseOutcomeReport, NoRenderApi)
{
    // A reporter receives `TestResult::Pass` for a test case that passed. For a test
    // case that failed, it receives `TestResult::Fail` and then two messages: the name
    // of the test case, and its failure.
    //
    const LuaTestCaseOutcome outcomes[] = {
        {.testCaseName = "the case that passed", .failure = nullptr},
        {.testCaseName = "the case that failed", .failure = "what the case raised"},
    };
    RecordingTestReporter reporter;
    reportLuaTestCaseOutcomes(outcomes, &reporter);

    const char* expectedCalls = "pass\n"
                                "fail\n"
                                "failure message: the case that failed\n"
                                "failure message: what the case raised\n";
    SLANG_CHECK(reporter.calls == expectedCalls);
}
