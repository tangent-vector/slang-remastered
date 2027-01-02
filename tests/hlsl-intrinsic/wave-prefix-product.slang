//TEST:COMPARE_COMPUTE(targets=vk):-render-feature hardware-device

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(dispatchThreadID.x);

    var v1 : float2 = float2(1, float(idx + 1));

    var r0 : int = WavePrefixProduct(idx + 1);
    var r1 : float2 = WavePrefixProduct(v1);

    var r2 : int = int(r1.x) + int(r1.y) - 1;

    outputBuffer[idx] = r0 + (r2 << 16);

}
