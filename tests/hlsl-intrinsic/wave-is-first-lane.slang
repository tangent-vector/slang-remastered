//TEST:COMPARE_COMPUTE(targets=vk):-render-feature hardware-device

// WGSL doesn't support wave functions in a dynamic control flow; it works only with uniform control flow.

//TEST_INPUT:ubuffer(data=[0 0 0 0  0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(dispatchThreadID.x);

    if (idx < 3)
    {
        // Diverge!!
        outputBuffer[idx] = -1;
        return;
    }

    var value : int = 0;
    outputBuffer[idx] = WaveIsFirstLane();
}
