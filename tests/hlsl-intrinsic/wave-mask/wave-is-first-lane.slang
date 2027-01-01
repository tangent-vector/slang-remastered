//TEST:COMPARE_COMPUTE(targets=vk):-render-feature hardware-device

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let mask0 : WaveMask = 0xff;

    var idx : int = int(dispatchThreadID.x);

    let mask1 : WaveMask = WaveMaskBallot(mask0, idx < 3);
    if (idx < 3)
    {
        // Diverge!!
        outputBuffer[idx] = -1;
        return;
    }

    let mask2 : WaveMask = mask0 & ~mask1;

    outputBuffer[idx] = WaveMaskIsFirstLane(mask2);
}