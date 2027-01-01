// compute-system-values.slang

//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 2, 1)]
entry_point computeMain(
    [SystemValue("GroupThreadID")] groupThreadID : uint2,
    [SystemValue("GroupIndex")] groupIndex : int,
    [SystemValue("DispatchThreadID")] dispatchThreadID : uint3,
    [SystemValue("GroupID")] groupID : int2)
{
    var tid : int = groupID.x + groupIndex;

    var value : int = 0;
    value = value*16 + groupIndex;
    value = value*16 + groupID.x;
    value = value*16 + groupID.y;
    value = value*16 + int(groupThreadID.x);
    value = value*16 + int(groupThreadID.y);
    value = value*16 + int(dispatchThreadID.x);
    value = value*16 + int(dispatchThreadID.y);

    outputBuffer[tid] = value;
}
