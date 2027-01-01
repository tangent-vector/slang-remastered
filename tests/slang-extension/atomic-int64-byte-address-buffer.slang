// No atomic support on CPU
// No support for int64_t on DX11
// No support for int64_t on fxc - we need SM6.0 and dxil
// https://docs.microsoft.com/en-us/windows/win32/direct3dhlsl/hlsl-shader-model-6-0-features-for-direct3d-12
//TEST:COMPARE_COMPUTE(targets=vk):-render-features atomic-int64

// The test doesn't directly use this, but having this defined makes the 0 slot available if NVAPI is going to be used
// Only strictly necessary on the D3D12 path
//TEST_INPUT:ubuffer(data=[0 0 0 0 ], stride=4):name=nvapiBuffer
param nvapiBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[0 1 2 3 4 5 6 7]):out,name=outputBuffer
param outputBuffer : RWByteAddressBuffer;

[shader("compute")]
[numthreads(16, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var idx : int = (tid & 3) ^ (tid >> 2);

    var previousValue : int64_t = 0;
    outputBuffer.InterlockedAddI64((idx << 3), 1, previousValue);

    var anotherIdx : int = tid >> 2;
    outputBuffer.InterlockedAddI64(anotherIdx << 3, 3);

    // Bit logical
    outputBuffer.InterlockedOrU64((idx << 3), (uint64_t(2) << 32) | (tid << 4));
    outputBuffer.InterlockedXorU64((idx << 3), tid << 8);
    outputBuffer.InterlockedAndU64((idx << 3), (uint64_t(tid | 2) << 32) |  0xffffffffffffffffULL);
}

