//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type

//TEST_INPUT: ubuffer(data=[0]):name=buffer
param buffer : RWByteAddressBuffer;

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain( [SystemValue("DispatchThreadID")] dispatchThreadID : uint2 )
{
    buffer.InterlockedAddF32(0, 1.0f);
    outputBuffer[dispatchThreadID.x] = buffer.Load<float>(0);
}