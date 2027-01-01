//TEST:COMPARE_COMPUTE(targets=vk):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(dispatchThreadID.x);

    var mask : WaveMask = WaveGetActiveMask();
    var multi : uint4 = WaveGetActiveMulti();

    // Should be 0xf, because numthreads is 4, 1, 1
    outputBuffer[idx * 2 + 0] = int(mask);
    outputBuffer[idx * 2 + 1] = int(multi.x);
}