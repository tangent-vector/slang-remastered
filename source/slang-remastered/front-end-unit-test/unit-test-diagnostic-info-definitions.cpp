// unit-test-diagnostic-info-definitions.cpp

//
// This file tests that the executable `slang-remastered-front-end-unit-test` holds the
// definitions of the `DiagnosticInfo` objects that `source/slang/slang-diagnostic-infos.h`
// declares. The list of the headers that the front end may include, which is in
// `../CMakeLists.txt`, lets the front end refer to those objects.
//
// The executable links neither compiler library, so the build compiles
// `source/slang/slang-diagnostic-infos.cpp`, the one file that defines those objects, into
// the executable. The test below refers to one of the objects. When the executable does
// not hold the definitions of that file, the linker cannot link the executable, and none
// of its unit tests runs. `tools/slang-unit-test/unit-test-diagnostic-infos.cpp` tests what
// a diagnostic sink writes for such an object.
//

#include "slang/slang-diagnostic-infos.h"
#include "unit-test/slang-unit-test.h"

SLANG_UNIT_TEST(diagnosticInfoObjectIsDefinedInThisExecutable, NoRenderApi)
{
    // The comparison only reads `breakOutsideLoopInfo`, so that the linker needs the definition,
    // and any object would serve. `source/slang/slang-diagnostics.lua` gives its code, 30003.
    //
    SLANG_CHECK(Slang::Diagnostics::breakOutsideLoopInfo.id == 30003);
}
