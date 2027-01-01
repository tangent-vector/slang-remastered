// No atomic support on CPU
// No support for int64_t on DX11
//TEST:COMPARE_COMPUTE(targets=vk):-render-features atomic-int64

// The test doesn't directly use this, but having this defined makes the 0 slot available if NVAPI is going to be used
// Only strictly necessary on the D3D12 path
//TEST_INPUT:ubuffer(data=[0 0 0 0 ], stride=4):name=nvapiBuffer
param nvapiBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[0 1 2 3 4 5 6 7]):out,name=outputBuffer
param outputBuffer : RWByteAddressBuffer;

// With only 4 threads there is no contention - which makes for a simple test
// but doesn't actually test for the exchange atomicity
[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var idx : int = dispatchThreadID.x;

    // Try directly reading
    var currentValue2 : uint2 = outputBuffer.Load2(idx << 3);
    var currentValue : uint64_t = uint64_t(currentValue2.y) | currentValue2.x;

    var readValue : uint64_t = outputBuffer.InterlockedExchangeU64(idx << 3, currentValue + 1);
}