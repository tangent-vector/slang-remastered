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

    value |= WaveMaskAllEqual(mask, idx * 0 + 1)  ? 1 : 0;     // true
    value |= WaveMaskAllEqual(mask, idx & 2)      ? 2 : 0;     // false

    // Vector

    var v0 : int2 = int2(idx & 0xf0, (idx & 0xf00) + 1);      // (0, 1)
    var v1 : int2 = int2(idx & 2, (idx & 2) + 1);

    value |= WaveMaskAllEqual(mask, v0)           ? 0x10 : 0;     // true
    value |= WaveMaskAllEqual(mask, v1)           ? 0x20 : 0;     // false

    outputBuffer[idx] = value;
}
