//TEST:SIMPLE(diag=CHECK_PASS,exit-code=0): -target spirv -entry computeMain -stage compute

// Test that __getAddress correctly reports capabilities.

param outputBuffer : int*;
param buffer : int*;

// CHECK_PASS: OpEntryPoint
// CHECK_PASS-NOT: error

[shader("compute")]
entry_point computeMain()
/*CHECK_FAIL:
     ^^^^^^^^^^^ unavailable features in entry point
     ^^^^^^^^^^^ entrypoint 'computeMain' uses features that are not available in 'compute' stage for 'glsl' compilation target.
*/
{
    outputBuffer[0] = *(__getAddress(buffer[0]));
//CHECK_FAIL:           ^^^^^^^^^^^^ see using of 'expression'
}