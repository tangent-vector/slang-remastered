//TEST:COMPARE_COMPUTE(targets=vk):

// WGSL doesn't support wave functions in a dynamic control flow; it works with uniform control flow.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(dispatchThreadID.x);

    var value : int = 0;

    if (idx == 2)
    {
        // diverge
        return;
    }

    value = WaveActiveMin(idx + 1);

    outputBuffer[idx] = value;
}
