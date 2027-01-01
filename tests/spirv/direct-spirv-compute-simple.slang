// direct-spirv-compute-simple.slang
//DISABLE_TEST:SIMPLE:-target spirv -entry computeMain -stage compute
//TEST:COMPARE_COMPUTE(targets=all):

// Test runinng a shader generated from direct SPIR-V emit.

//TEST_INPUT:set resultBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param resultBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var threadId : uint = dispatchThreadID.x;
    var result : uint = threadId + 1;
    result = result - 1;
    result = result * 2;
    result = result / 2;
    result = result % 3;
    result = (result ^ 7);
    result = (result & 7);
    result = (result | 8);
    resultBuffer[threadId] = result;
}
