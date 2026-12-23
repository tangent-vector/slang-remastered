// unit-test-node-schema.cpp

//
// This file tests `defineNodeClasses`, the function of
// `../front-end/schema/slang-remastered-node-schema.lua` that defines the node classes of
// a node schema. The function is Lua code that the build runs, so its test cases are Lua
// code as well, in `unit-test-node-schema.lua`. The text template below runs them, and
// the unit test reports their outcomes, as `lua-test-cases.lua` and `lua-test-cases.h`
// describe.
//

#include "slang-remastered/front-end-unit-test/lua-test-cases.h"

namespace
{

// The template below runs the test cases of `unit-test-node-schema.lua`, and generates
// one element of this array for each case.
//
const LuaTestCaseOutcome kTestCaseOutcomes[] = {
#if 0 // FIDDLE TEMPLATE:
% local luaTestCases = require("source/slang-remastered/front-end-unit-test/lua-test-cases.lua")
% local testCases =
%     require("source/slang-remastered/front-end-unit-test/unit-test-node-schema.lua")
$(luaTestCases.getOutcomeInitializers(luaTestCases.runTestCases(testCases)))
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end-unit-test/unit-test-node-schema.cpp.fiddle"
#endif // FIDDLE END
};

} // namespace

SLANG_UNIT_TEST(nodeSchema, NoRenderApi)
{
    reportLuaTestCaseOutcomes(kTestCaseOutcomes, getTestReporter());
}
