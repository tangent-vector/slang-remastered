//TEST:COMPARE_COMPUTE(targets=vk):-render-feature hardware-device

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(dispatchThreadID.x);

    var v1 : float2 = float2(1, float(1 << idx));

    var r0 : int = WavePrefixSum(1 << idx);
    var r1 : float2 = WavePrefixSum(v1);

    var r2 : int = int(r1.x) + int(r1.y) - idx;

    outputBuffer[idx] = r0 + (r2 << 16);
}
