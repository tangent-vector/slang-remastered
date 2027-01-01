// No support for uint64_t on DX11
// No support for uint64_t on fxc - we need SM6.0 and dxil
// https://docs.microsoft.com/en-us/windows/win32/direct3dhlsl/hlsl-shader-model-6-0-features-for-direct3d-12
//TEST:COMPARE_COMPUTE(targets=vk):-render-feature int64

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : uint64_t = dispatchThreadID.x;

    var ti : uint64_t = 0;

    ti += max(2, idx);
    ti += min(idx, 1ull);
    ti += clamp(idx * 10, 11, 23);

    ti += countbits(uint(idx * 13));

    // Math
    ti = ti - idx;
    ti = ti + (ti % (idx + 5));
    ti = ti + (ti / (idx + 20));

    // Logical ops
    ti = ti | idx;
    ti = ti ^ (idx & (idx + 1));

    // Shift
    ti = ti + (idx >> 1);
    ti = ti + (idx << 2);

    var v : uint64_t = uint64_t(ti) * 0x8000100354354354ull;
    // Let's check all the bits make it
    var u : uint64_t = v | 0x8000000000000000ull;

    v = max(u, v);

    outputBuffer[dispatchThreadID.x] = int(v) ^ int(v >> 32);
}
