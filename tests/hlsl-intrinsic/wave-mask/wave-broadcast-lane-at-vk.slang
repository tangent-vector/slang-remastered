//TEST:COMPARE_COMPUTE(targets=vk):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let mask : WaveMask = 0xf;

    var idx : int = int(dispatchThreadID.x);

    var value : int = 0;

    // Scalar

    value += WaveMaskBroadcastLaneAt(mask, idx, 1);

    // vector

    {
        var v : float2 = float2(float(idx + 1), float(idx + 2));
        var readValue : float2 = WaveMaskBroadcastLaneAt(mask, v, 4 & 3);

        value += int(readValue[0] + readValue[1]);
    }

    outputBuffer[idx] = value;
}
