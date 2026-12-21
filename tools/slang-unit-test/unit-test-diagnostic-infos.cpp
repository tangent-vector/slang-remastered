// unit-test-diagnostic-infos.cpp
//
// Contract under test
// -------------------
// `slang/slang-diagnostic-infos.h` declares a `DiagnosticInfo` object for each
// diagnostic that `slang-diagnostics.lua` defines, and it includes no header
// of `source/slang`. A translation unit that includes
// `slang/slang-diagnostic-infos.h`, and no other header of `source/slang`,
// can therefore refer to a diagnostic by the name of its object, and can pass
// the object to `DiagnosticSink::diagnose(pos, info)`. The text that the
// function then writes holds the severity and the code of the diagnostic,
// and the message of the diagnostic with each interpolation still in place.
//
// This file is such a translation unit, and it checks the contract in three
// parts:
//
// - A preprocessor check establishes that this file does not include
//   `slang/ast/slang-ast-support-types.h`, directly or through another
//   header. Every header that defines AST nodes includes that header, so the
//   check covers those headers. It does not cover the other headers of
//   `source/slang`.
// - A unit test passes the object of a diagnostic whose message has no
//   interpolations, and checks the severity, the code, and the message in
//   the text that the sink writes.
// - A unit test passes the object of a diagnostic whose message has an
//   interpolation, and checks that the text holds the interpolation as the
//   definition writes it.

#include "compiler-core/slang-diagnostic-sink.h"
#include "slang/slang-diagnostic-infos.h"
#include "unit-test/slang-unit-test.h"

using namespace Slang;

//
// `slang/ast/slang-ast-support-types.h` defines the macro
// `SLANG_AST_NODE_VIRTUAL_CALL`, so the macro is defined in every file that
// includes that header, directly or through another header.
//
// We test for the macro because the preprocessor can test whether a macro is
// defined, and cannot test whether a type is. The check below would hold in
// every file if that header stopped defining the macro.
// `unit-test-diagnostic-infos-control.cpp` guards against that case: it
// includes the header, and it fails to compile when the macro is not defined.
//
// The check tests everything that the compiler has read before it. In a build
// that combines this file with other files into one translation unit, the
// check therefore also fails for a header that an earlier file includes.
//

#ifdef SLANG_AST_NODE_VIRTUAL_CALL
#error "this file includes slang/ast/slang-ast-support-types.h"
#endif

SLANG_UNIT_TEST(diagnosticWithoutInterpolationsCanBeEmittedWithoutASTHeaders, NoRenderApi)
{
    // A default-constructed sink has no writer, so it writes the text of the
    // diagnostic to its `outputBuffer`. It also has no flags set, and it has
    // the default diagnostic format, so `diagnose(pos, info)` writes the text
    // as the severity, the code, and the message, without a source location.
    //
    DiagnosticSink sink;
    sink.diagnose(SourceLoc(), Diagnostics::breakOutsideLoopInfo);

    // The expected text is the point of this test: it shows that the object
    // carries the severity, the code, and the message that
    // `slang-diagnostics.lua` gives to `break-outside-loop`. That message has
    // no interpolations, so the text holds it as the definition writes it.
    //
    SLANG_CHECK(
        sink.outputBuffer == "error 30003: 'break' must appear inside loop or switch constructs\n");
}

SLANG_UNIT_TEST(diagnosticWithInterpolationIsEmittedWithTheInterpolationInPlace, NoRenderApi)
{
    // The sink writes the text of the diagnostic as in the test above.
    //
    DiagnosticSink sink;
    sink.diagnose(SourceLoc(), Diagnostics::cannotOpenFileInfo);

    // This test records a limitation that `slang-diagnostic-infos.h` warns
    // about, and not behavior that code may rely on. `diagnose(pos, info)`
    // does not replace the interpolation `~path` in the message of
    // `cannot-open-file`, so the text holds the interpolation. A change that
    // makes `DiagnosticSink` reject such a message format should replace this
    // test with a test of the rejection.
    //
    SLANG_CHECK(sink.outputBuffer == "error 1: cannot open file '~path'\n");
}
