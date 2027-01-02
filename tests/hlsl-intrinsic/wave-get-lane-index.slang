//TEST:COMPARE_COMPUTE(targets=vk):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : uint = dispatchThreadID.x;
    var laneId : uint = WaveGetLaneIndex();
    // The laneCount will be dependent on target hardware. It seems a count of 1 is valid in spec.
    // For now we'll just check it's not 0.
    var laneCount : uint = WaveGetLaneCount();
    outputBuffer[idx] = int(uint(((laneCount > 0) ? 0x100 : 0)) + laneId);
}
