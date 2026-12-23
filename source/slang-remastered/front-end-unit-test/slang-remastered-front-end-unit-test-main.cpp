// slang-remastered-front-end-unit-test-main.cpp

//
// # Running the Unit Tests of the Remastered Front End
//
// This file implements the `main` function of `slang-remastered-front-end-unit-test`, the
// executable that runs the unit tests of the remastered front end. `slang-remastered.md`
// says how to build and run the executable.
//
// The other `.cpp` files of this directory define the unit tests, with the macro
// `SLANG_UNIT_TEST` of `unit-test/slang-unit-test.h`. During static initialization, the
// macro registers each test in the registry of unit tests that
// `unit-test/slang-unit-test.cpp` defines, so this file names no test: `main` runs every
// test that the registry holds, in the order of their registration, which C++ does not
// specify between source files.
//
// The executable links the remastered front end as a static library, and it links
// neither compiler library. A test can therefore call any function that a header of the
// front end declares. A test receives a context whose fields are all null or zero: the
// executable has no compiler library to create a global session with, and it supplies no
// directory and no render API only because none of the unit tests needs one.
//
// The file has three parts:
//
// - `StandardOutputTestReporter` decides the outcome of each test from what the test
//   reports, counts the outcomes, and writes them to standard output.
// - `runUnitTest` keeps an exception that escapes one test from ending the run.
// - `main` runs every test, and its exit code tells its caller whether the run passed.
//
// `tools/slang-static-unit-test/slang-static-unit-test-main.cpp` implements the `main`
// function of `slang-static-unit-test`, which runs the unit tests that link the legacy
// library statically. The two files share no code, and they give a test the same outcome
// for every result and message that `unit-test/slang-unit-test.h` names, so a change to
// the rules for the outcome in one file belongs in the other as well.
//

#include "core/slang-common.h"
#include "core/slang-exception.h"
#include "unit-test/slang-unit-test.h"

#include <exception>
#include <stdio.h>

namespace
{

/// A test reporter that counts the outcomes of the unit tests, and writes each outcome to
/// standard output.
///
/// A test has one of three outcomes:
///
/// - A test fails when it reports a result other than `TestResult::Pass` and
///   `TestResult::Ignored`, or a message of a type other than `TestMessageType::Info`.
/// - A test that does not fail is ignored when it reports `TestResult::Ignored`, as
///   `SLANG_IGNORE_TEST` does.
/// - Every other test passes.
///
/// The reporter requires its caller to call `startTest` before a test runs and `endTest`
/// after it, and requires the test to report its results and its messages between the
/// two calls, from one thread at a time.
///
/// The reporter writes the name of a test when the test starts, and the outcome of the
/// test when the test ends. Between the two, it writes each failing result that comes
/// with the text and the source location of its check, and each message, when the test
/// reports it. A person reads those lines, and their wording is not a format that a
/// program can rely on. The reporter does not flush the lines: to keep the lines of a
/// test that ends the process, a caller may turn off the buffering of standard output.
///
class StandardOutputTestReporter : public ITestReporter
{
public:
    /// The number of tests that have ended and passed.
    ///
    int passedTestCount = 0;

    /// The number of tests that have ended and failed.
    ///
    int failedTestCount = 0;

    /// The number of tests that have ended and were ignored.
    ///
    int ignoredTestCount = 0;

    virtual SLANG_NO_THROW void SLANG_MCALL startTest(const char* testName) override
    {
        m_currentTestReportedFailure = false;
        m_currentTestReportedIgnored = false;

        // A test can end the process, for example with an access violation. We write the
        // name before the test runs, so that standard output, if unbuffered, names the test.
        //
        printf("%s\n", testName);
    }

    virtual SLANG_NO_THROW void SLANG_MCALL addResult(TestResult result) override
    {
        if (isFailingResult(result))
            m_currentTestReportedFailure = true;
        if (result == TestResult::Ignored)
            m_currentTestReportedIgnored = true;
    }

    virtual SLANG_NO_THROW void SLANG_MCALL addResultWithLocation(
        TestResult result,
        const char* testText,
        const char* file,
        int line) override
    {
        addResult(result);
        if (isFailingResult(result))
            printf("    failed: %s\n        at %s:%d\n", testText, file, line);
    }

    virtual SLANG_NO_THROW void SLANG_MCALL addResultWithLocation(
        bool testSucceeded,
        const char* testText,
        const char* file,
        int line) override
    {
        TestResult result = testSucceeded ? TestResult::Pass : TestResult::Fail;
        addResultWithLocation(result, testText, file, line);
    }

    // A test can report an execution time, which has no bearing on its outcome, so the
    // reporter does nothing with it.
    virtual SLANG_NO_THROW void SLANG_MCALL addExecutionTime(double) override {}

    virtual SLANG_NO_THROW void SLANG_MCALL
    message(TestMessageType type, const char* message) override
    {
        printf("    %s\n", message);

        // A message of the type `TestFailure` describes how the test failed, and a message
        // of the type `RunError` describes an error that kept the test from running
        // correctly. Either one means that the test did not pass.
        //
        if (type != TestMessageType::Info)
            m_currentTestReportedFailure = true;
    }

    virtual SLANG_NO_THROW void SLANG_MCALL endTest() override
    {
        // A test can report a failing result and `TestResult::Ignored` as well. We count
        // such a test as failed, so that a failure is never reported as something milder.
        //
        if (m_currentTestReportedFailure)
        {
            failedTestCount++;
            printf("    FAILED\n");
        }
        else if (m_currentTestReportedIgnored)
        {
            ignoredTestCount++;
            printf("    ignored\n");
        }
        else
        {
            passedTestCount++;
            printf("    passed\n");
        }
    }

private:
    /// Does a test that reports the given result fail?
    ///
    static bool isFailingResult(TestResult result)
    {
        switch (result)
        {
        case TestResult::Pass:
        case TestResult::Ignored:
            return false;

        case TestResult::Fail:
            return true;

        // `slang-test` keeps track of expected failures and of retries with `ExpectedFail`
        // and `PendingRetry`, and `Uninitialized` stands for a result that nothing has
        // set. A test of this executable has no reason to report one of the three, or a
        // value that `TestResult` does not name, and we treat each of them as a failure
        // so that an unexpected result cannot pass unnoticed.
        //
        case TestResult::ExpectedFail:
        case TestResult::PendingRetry:
        case TestResult::Uninitialized:
        default:
            return true;
        }
    }

    //
    // The two fields below record what the test that is running has reported so far.
    // `startTest` clears them, and `endTest` decides the outcome of the test from them.
    //

    bool m_currentTestReportedFailure = false;
    bool m_currentTestReportedIgnored = false;
};

/// Report to `reporter` that an exception escaped the test that is running, which fails
/// that test.
///
/// `description` is the text that the exception carries, or a clause that says why that
/// text is not known.
///
void reportEscapedException(StandardOutputTestReporter* reporter, const char* description)
{
    reporter->message(TestMessageType::RunError, "an exception escaped the test:");
    reporter->message(TestMessageType::RunError, description);
}

/// Run a unit test, and report to `reporter`, as a failure of the test, an exception
/// that escapes the test.
///
/// `reporter` must be the reporter that the registry holds, to which the test reports its
/// own results. The caller must start the test on `reporter` before the call, and end the
/// test after the call.
///
void runUnitTest(
    UnitTestFunc testFunc,
    UnitTestContext* context,
    StandardOutputTestReporter* reporter)
{
    SLANG_RELEASE_ASSERT(reporter == getTestReporter());

    // The function that `SLANG_UNIT_TEST` defines catches only `AbortTestException`, which
    // a test throws in order to abort itself. We catch every other exception here, so
    // that the tests after this one still run.
    //
    try
    {
        testFunc(context);
    }
    catch (const Slang::Exception& exception)
    {
        // The code under test can throw an exception whose type derives from
        // `Slang::Exception`, for example for a failed `SLANG_RELEASE_ASSERT`. That type
        // does not derive from `std::exception`, and it carries its text in `Message`, so
        // it has a clause of its own.
        //
        reportEscapedException(reporter, exception.Message.getBuffer());
    }
    catch (const std::exception& exception)
    {
        reportEscapedException(reporter, exception.what());
    }
    catch (...)
    {
        reportEscapedException(reporter, "the exception is of an unknown type");
    }
}

} // namespace

// `unit-test/slang-unit-test.cpp` defines this function, which returns the registry of
// the executable's unit tests, and no header declares it.
//
extern "C" IUnitTestModule* slangUnitTestGetModule();

/// Run every unit test that the executable holds, and write the outcome of each test,
/// and then the number of tests with each outcome, to standard output.
///
/// Returns 0 when the executable holds at least one test and no test failed. Returns 1
/// when a test failed, and when the executable holds no test, which `main` also reports
/// as an error on standard error.
///
int main()
{
    // `SLANG_UNIT_TEST` registered the unit tests before `main` began.
    //
    IUnitTestModule* testRegistry = slangUnitTestGetModule();

    // A run that finds no unit test fails, because it would otherwise look like a run in
    // which every test passed. A build could leave the tests out of the executable, for
    // example if the tests moved into a static library, from which a linker takes only
    // the object files that something refers to.
    //
    SlangInt testCount = testRegistry->getTestCount();
    if (testCount == 0)
    {
        fprintf(stderr, "error: the executable holds no unit test\n");
        return 1;
    }

    // A test can end the process, for example with an access violation. We turn off the
    // buffering of standard output before we write to it, so that the output then still
    // holds everything that the reporter wrote before the process ended.
    //
    setvbuf(stdout, nullptr, _IONBF, 0);

    // The checks of a unit test report to the reporter that the registry holds.
    //
    StandardOutputTestReporter reporter;
    testRegistry->setTestReporter(&reporter);

    // A unit test takes a `UnitTestContext`, whose fields give the test a global session,
    // two directories, the set of render APIs that are enabled, and the debugging options
    // of those APIs. This executable has no compiler library to create a global session
    // with, and none of its unit tests needs a directory or a render API, so we leave
    // every field of the context null or zero, and `main` runs a test without looking at
    // the render APIs that its definition names. A test that needs a directory or a
    // render API is a reason to supply one here.
    //
    UnitTestContext context = {};

    for (SlangInt testIndex = 0; testIndex < testCount; testIndex++)
    {
        reporter.startTest(testRegistry->getTestName(testIndex));
        runUnitTest(testRegistry->getTestFunc(testIndex), &context, &reporter);
        reporter.endTest();
    }

    // The registry outlives the reporter, so `main` takes the reporter back out of it.
    //
    testRegistry->setTestReporter(nullptr);

    printf(
        "%d passed, %d failed, %d ignored\n",
        reporter.passedTestCount,
        reporter.failedTestCount,
        reporter.ignoredTestCount);

    // The exit code tells the caller of the executable whether a test failed.
    //
    if (reporter.failedTestCount != 0)
        return 1;
    return 0;
}
