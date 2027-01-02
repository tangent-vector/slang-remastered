// bool-vector.slang

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type

// Test direct SPIR-V emit on arrays in uniforms.

//TEST_INPUT:set resultBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param resultBuffer : RWStructuredBuffer<uint>;

struct Data
{
    var bv : bool4;
}

//TEST_INPUT:set dataBuffer = ubuffer(data=[0 1 1 0], stride=4)
param dataBuffer : RWStructuredBuffer<Data>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // CHECK: 0
    // CHECK: 100
    resultBuffer[0] = uint(dataBuffer[0].bv.x);
    resultBuffer[1] = uint(dataBuffer[0].bv.y ? 100 : 0);
}
