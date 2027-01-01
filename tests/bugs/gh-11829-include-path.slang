//TEST:SIMPLE(filecheck=CHECK-SPIRV): -target spirv -entry computeMain -stage compute

import "gh-11829\rtx\utility\common.slang";

param output : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    output[0] = testFunction();
}

//CHECK-CUDA: extern "C" __global__ void computeMain()
//CHECK-HLSL: void computeMain()
//CHECK-SPIRV: %computeMain = OpFunction
