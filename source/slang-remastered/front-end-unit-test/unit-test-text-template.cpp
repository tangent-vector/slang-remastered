// unit-test-text-template.cpp

//
// This file tests that the build evaluates a text template in a source file of this
// directory, and that the template can load a Lua file.
// `../front-end/front-end.md` says how the build evaluates text templates.
//

#include "unit-test/slang-unit-test.h"

namespace
{

// The template below loads the list of numbers that `unit-test-text-template.lua` holds,
// computes their sum in Lua, and generates the definition of a constant with that value.
// This file compiles only when the build has generated the definition.
//
#if 0 // FIDDLE TEMPLATE:
% local data = require("source/slang-remastered/front-end-unit-test/unit-test-text-template.lua")
% local sum = 0
% for _, term in ipairs(data.terms) do
%     sum = sum + term
% end
const int kSumOfTerms = $(sum);
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end-unit-test/unit-test-text-template.cpp.fiddle"
#endif // FIDDLE END

} // namespace

SLANG_UNIT_TEST(textTemplate, NoRenderApi)
{
    // The expected value repeats the numbers that `unit-test-text-template.lua` holds, so
    // the check fails unless the constant is the sum that the template computes from
    // those numbers.
    //
    SLANG_CHECK(kSumOfTerms == 1 + 2 + 3 + 4);
}
