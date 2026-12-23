// unit-test-node-schema.cpp

//
// This file tests `../front-end/schema/node-schema.lua`, the helper that reads a node
// schema. The helper is Lua code that the build runs, so its test cases are Lua code as
// well, in `unit-test-node-schema.lua`. The build runs the test cases when it evaluates
// the text template below, and the unit test of this file reports their outcomes.
//

#include "unit-test/slang-unit-test.h"

namespace
{

/// The outcome of one test case of `unit-test-node-schema.lua`.
///
struct TestCaseOutcome
{
    /// What the test case tests.
    ///
    const char* name;

    /// The message of the error that the test case raised, or null when the test case
    /// raised no error.
    ///
    const char* failure;
};

// The template below runs each test case, and generates one element of this array for
// it. A test case that raises an error does not fail the build: the array records the
// message of the error, so that the unit test can report the case by its name.
//
// clang-format off
const TestCaseOutcome kTestCaseOutcomes[] = {
#if 0 // FIDDLE TEMPLATE:
% local testCases = require("source/slang-remastered/front-end-unit-test/unit-test-node-schema.lua")
% -- Get the C++ string literal for `text`.
% local function getStringLiteral(text)
%     return '"' .. text:gsub('[\\"]', '\\%0'):gsub("\n", "\\n") .. '"'
% end
% for _, testCase in ipairs(testCases) do
%     local didPass, failure = pcall(testCase.run)
    {$(getStringLiteral(testCase.name)), $(didPass and "nullptr" or getStringLiteral(tostring(failure)))},
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end-unit-test/unit-test-node-schema.cpp.fiddle"
#endif // FIDDLE END
};
// clang-format on

} // namespace

SLANG_UNIT_TEST(nodeSchema, NoRenderApi)
{
    // We report one result for each test case, with the name of the case as the text of
    // the result, and we add the message of the error for a case that raised one.
    //
    for (const TestCaseOutcome& outcome : kTestCaseOutcomes)
    {
        const bool didPass = outcome.failure == nullptr;
        getTestReporter()->addResultWithLocation(didPass, outcome.name, __FILE__, __LINE__);
        if (!didPass)
            getTestReporter()->message(TestMessageType::TestFailure, outcome.failure);
    }
}
