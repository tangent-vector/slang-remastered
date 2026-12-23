// unit-test-diagnostic-infos.cpp

//
// This file tests that the executable of these unit tests holds the `DiagnosticInfo`
// objects that `source/slang/slang-diagnostic-infos.h` declares.
//
// The executable does not link the common objects, which define those objects for a
// compiler library, so it takes them from the static library
// `slang-remastered-diagnostic-infos`. The test refers to one object. It does not link
// when the executable holds no definition of that object, and it fails when the object does
// not hold the code and the severity that the definition of its diagnostic gives.
//

#include "slang/slang-diagnostic-infos.h"
#include "unit-test/slang-unit-test.h"

SLANG_UNIT_TEST(diagnosticInfoObjectHoldsTheCodeAndTheSeverityOfItsDefinition, NoRenderApi)
{
    // The definition of the diagnostic is as follows:
    //
    //     err(
    //         "front-end-cannot-compile-source",
    //         137,
    //         "the '~frontEnd' front end cannot compile source code"
    //     )
    //
    const Slang::DiagnosticInfo& info = Slang::Diagnostics::frontEndCannotCompileSourceInfo;

    SLANG_CHECK(info.id == 137);
    SLANG_CHECK(info.severity == Slang::Severity::Error);
}
