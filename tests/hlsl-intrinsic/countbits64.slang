//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHK):
// No support for uint64_t on fxc - we need SM6.0 and dxil to use uint64_t with d3d12
// https://docs.microsoft.com/en-us/windows/win32/direct3dhlsl/hlsl-shader-model-6-0-features-for-direct3d-12
// wgpu only has 32-bit support, so we do not try and test it here

//CHK:1

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var r1 : uint = countbits(0b1ULL << 32);
    var r2 : uint2 = countbits(uint64_t2(0b0ULL << 32, 0b1ULL << 32));
    var r3 : uint3 = countbits(uint64_t3(0b0ULL << 32, 0b1ULL << 32, 0b11ULL << 32));
    var r4 : uint4 = countbits(uint64_t4(0b0ULL << 32, 0b1ULL << 32, 0b11ULL << 32, 0b111ULL << 32));

    var r5 : uint = countbits(0b1LL << 32);
    var r6 : uint2 = countbits(int64_t2(0b0LL << 32, 0b1LL << 32));
    var r7 : uint3 = countbits(int64_t3(0b0LL << 32, 0b1LL << 32, 0b11LL << 32));
    var r8 : uint4 = countbits(int64_t4(0b0LL << 32, 0b1LL << 32, 0b11LL << 32, 0b111LL << 32));

    var bigShiftU32 : uint = 0b1110U << 31;
    var bigShiftI32 : int = 0b11110 << 31;

    var bitCountBigShiftU32 : uint = countbits(bigShiftU32);
    var bitCountBigShiftI32 : uint = countbits(bigShiftI32);

    outputBuffer[0] = true
        && (r1 == 1)
        && (r2.x == 0 && r2.y == 1)
        && (r3.x == 0 && r3.y == 1 && r3.z == 2)
        && (r4.x == 0 && r4.y == 1 && r4.z == 2 && r4.w == 3)
        && (r5 == 1)
        && (r6.x == 0 && r6.y == 1)
        && (r7.x == 0 && r7.y == 1 && r7.z == 2)
        && (r8.x == 0 && r8.y == 1 && r8.z == 2 && r8.w == 3)
        && (bitCountBigShiftU32 == 0 && bitCountBigShiftI32 == 0)
        ;
}
