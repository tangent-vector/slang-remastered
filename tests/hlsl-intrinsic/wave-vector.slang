//TEST:COMPARE_COMPUTE(targets=vk):-render-feature hardware-device

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let idx : int = int(dispatchThreadID.x);

    var v0 : int2 = int2(idx + 1, idx + 2);
    var v1 : float2 = float2(float(idx + 2), float(idx + 3));
    // NOTE! dxc only supports bit ops on uint and associated types NOT int
    var uv0 : uint2 = v0;

    var r0 : int2 = WaveActiveSum(v0);
    var r1 : float2 = WaveActiveSum(v1);
    var r2 : int2 = int2(WaveActiveBitXor(uv0));
    var r3 : int2 = int2(WaveActiveBitOr(uv0));
    var r4 : int2 = int2(WaveActiveBitAnd(uv0));

    var r : int2 = r0 + int2(r1) + r2 + r3 + r4;

    outputBuffer[idx] = r.x + r.y;
}
