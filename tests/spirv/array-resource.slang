// array-resource.slang

// Test direct SPIR-V emit on arrays of buffers.

//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry computeMain -stage compute
//TEST_INPUT:set resultBuffer = out ubuffer(data=[0 0 0 0], stride=4)

// Note: we can't run this test at the moment because gfx doesn't support allocating shader objects with unsized arrays.
//DISABLE_TEST:COMPARE_COMPUTE_EX(filecheck-buffer=BUFFER):-vk -compute -output-using-type

param inputBuffers : RWStructuredBuffer<uint>[];

param resultBuffer : RWStructuredBuffer<uint>;

//TEST_INPUT: set inputBuffers = {ubuffer(data=[1 0 0 0], stride=4), ubuffer(data=[2 0 0 0], stride=4)}

[shader("compute")]
[numthreads(4,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var threadId : uint = dispatchThreadID.x;
    resultBuffer[threadId] = inputBuffers[0][threadId] + inputBuffers[1][threadId];
    // CHECK: OpCapability RuntimeDescriptorArray
    // BUFFER: 3
}
