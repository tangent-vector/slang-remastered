// unit-test-front-end-name.cpp

//
// This file tests `getFrontEndName()`, which `slang-remastered-front-end.h` declares.
//

#include "slang-remastered/front-end/slang-remastered-front-end.h"
#include "unit-test/slang-unit-test.h"

#include <string.h>

SLANG_UNIT_TEST(frontEndName, NoRenderApi)
{
    SLANG_CHECK(strcmp(SlangRemastered::getFrontEndName(), "remastered") == 0);
}
