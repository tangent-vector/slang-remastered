import "glsl";

//TEST:SIMPLE(filecheck=CHECK): -target spirv
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=OUTPUT):
//CHECK: OpExecutionMode %computeMain LocalSize 1 2 3

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1u, 2u, 3)]
entry_point computeMain()
{
    let x : int = gl_WorkGroupSize.x;
    outputBuffer[0] = x;
    // OUTPUT: 1
}
