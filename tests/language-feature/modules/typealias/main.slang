//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Regression test for bug https://github.com/shader-slang/slang/issues/5808

// Using a type defined from a different module
// in a for loop should work.

import lib;

//TEST_INPUT:set output = out ubuffer(data=[0 0 0 0], stride=4)
param output : RWStructuredBuffer<i32>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // CHECK: 0
    // CHECK: 1
    // CHECK: 2
    // CHECK: 3
    for (var i : i32 = 0; i < 4; i++)
    {
        output[i] = i;
    }
}