//TEST:COMPARE_COMPUTE(targets=all):-compute-dispatch 3,1,1

//TEST_INPUT:ubuffer(data=[0 0 0 0  0 0 0 0  0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3, [SystemValue("GroupID")] groupID : uint3, [SystemValue("GroupThreadId")] groupThreadID : uint3)
{
    outputBuffer[dispatchThreadID.x] = int((dispatchThreadID.x << 8) | (groupID.x << 4) | (groupThreadID.x));
}
