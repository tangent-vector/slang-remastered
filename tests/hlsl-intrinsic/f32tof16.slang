//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(dispatchThreadID.x);

    // We want to test 0
    var value : float = 0.0f;
    // Produces some somewhat interesting numbers
    if (idx != 0)
    {
        value = (float(3 << idx));

        if ((idx & 1) != 0)
        {
            value = -value;
        }

        // Do the recip
        if ((idx & 4) != 0)
        {
            value = 1.0f / value;
        }
    }

    var r : uint = f32tof16(value);

    outputBuffer[idx] = r;
}
