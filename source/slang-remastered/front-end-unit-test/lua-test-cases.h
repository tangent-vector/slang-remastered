// lua-test-cases.h
#pragma once

///
/// This header lets a unit test of the front end report the outcomes of test cases that
/// are Lua code. `lua-test-cases.lua` says what such a test case and its outcome are, and
/// how a text template runs a list of test cases.
///
/// The source file of the unit test defines an array of `LuaTestCaseOutcome`, whose
/// elements a text template generates by running the test cases, and the unit test passes
/// the array to `reportLuaTestCaseOutcomes`. `../slang-remastered.md` shows such a unit
/// test in an example, under "Test Cases That Are Lua Code".
///
/// The declarations are in the global namespace, as are the declarations of
/// `unit-test/slang-unit-test.h` that a unit test uses with them.
///

#include "unit-test/slang-unit-test.h"

#include <stddef.h>

/// The outcome of one test case that is Lua code, which the build ran when it evaluated
/// a text template.
///
struct LuaTestCaseOutcome
{
    /// The name of the test case, which says what the test case tests.
    ///
    const char* testCaseName;

    /// The failure of the test case, or null when the test case raised no error.
    ///
    /// A failure is a text: the message of the error, and then a traceback, which says
    /// where in the Lua code the error arose. `lua-test-cases.lua` cuts the text to the
    /// length that its `MAX_FAILURE_LENGTH` gives, so the text holds only a part of a
    /// long traceback, and none after a long message.
    ///
    const char* failure;
};

/// Report the `outcomeCount` outcomes that begin at `outcomes` to a test reporter.
///
/// `reporter` receives one result for each outcome, in the order of the outcomes:
/// `TestResult::Pass` for a test case that raised no error, and `TestResult::Fail` for
/// any other. After each `TestResult::Fail`, the reporter receives two messages of the
/// type `TestMessageType::TestFailure`: the name of the test case, and then its failure.
/// The reporter receives no name for a test case that passed.
///
/// A unit test may pass the reporter that `getTestReporter()` returns. In the executable
/// of the front end's unit tests, that reporter fails the unit test for a
/// `TestResult::Fail`, so the unit test then fails when one of the test cases failed.
///
/// `outcomes` must point to at least `outcomeCount` outcomes, and `reporter` must not be null.
///
inline void reportLuaTestCaseOutcomes(
    const LuaTestCaseOutcome* outcomes,
    size_t outcomeCount,
    ITestReporter* reporter)
{
    //
    // This function is `inline` because each source file that includes this header compiles it.
    //

    for (size_t outcomeIndex = 0; outcomeIndex < outcomeCount; outcomeIndex++)
    {
        const LuaTestCaseOutcome& outcome = outcomes[outcomeIndex];
        if (outcome.failure == nullptr)
        {
            reporter->addResult(TestResult::Pass);
            continue;
        }

        // The test case ran during the build, so its failure has no location in a C++
        // file. We report the name of the test case, which says which test case failed,
        // and then its failure.
        //
        reporter->addResult(TestResult::Fail);
        reporter->message(TestMessageType::TestFailure, outcome.testCaseName);
        reporter->message(TestMessageType::TestFailure, outcome.failure);
    }
}

/// Report the outcomes of the array `outcomes` to a test reporter.
///
/// `reporter` receives what the overload that takes a pointer reports for these outcomes.
///
template<size_t OutcomeCount>
void reportLuaTestCaseOutcomes(
    const LuaTestCaseOutcome (&outcomes)[OutcomeCount],
    ITestReporter* reporter)
{
    // The loop is in the overload that takes a pointer, and not in each instance of this template.
    //
    reportLuaTestCaseOutcomes(outcomes, OutcomeCount, reporter);
}
