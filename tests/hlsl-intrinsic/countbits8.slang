//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHK):
//TODO: metal was previously failing but should work now after fixing vector type names
// Not testing the following:
// -dx12/hlsl, No support for uint8_t with hlsl
// -wgpu, only has 32-bit support

//CHK:1

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var r1 : uint = countbits(uint8_t(0b1U) << 4);
    var r2 : uint2 = countbits(uint8_t2(uint8_t(0b0U) << 4, uint8_t(0b1U) << 4));
    var r3 : uint3 = countbits(uint8_t3(uint8_t(0b0U) << 4, uint8_t(0b1U) << 4, uint8_t(0b11U) << 4));
    var r4 : uint4 = countbits(uint8_t4(uint8_t(0b0U) << 4, uint8_t(0b1U) << 4, uint8_t(0b11U) << 4, uint8_t(0b111U) << 4));

    var r5 : uint = countbits(int8_t(0b1) << 4);
    var r6 : uint2 = countbits(int8_t2(int8_t(0b0) << 4, int8_t(0b1) << 4));
    var r7 : uint3 = countbits(int8_t3(int8_t(0b0) << 4, int8_t(0b1) << 4, int8_t(0b11) << 4));
    var r8 : uint4 = countbits(int8_t4(int8_t(0b0) << 4, int8_t(0b1) << 4, int8_t(0b11) << 4, int8_t(0b111) << 4));

    var smallShiftU8 : uint8_t = uint8_t(0b1110) << 7;
    var smallShiftI8 : int8_t = int8_t(0b11110) << 7;

    var bitCountBigShiftU8 : uint = countbits(smallShiftU8);
    var bitCountBigShiftI8 : uint = countbits(smallShiftI8);

    outputBuffer[0] = true
        && (r1 == 1)
        && (r2.x == 0 && r2.y == 1)
        && (r3.x == 0 && r3.y == 1 && r3.z == 2)
        && (r4.x == 0 && r4.y == 1 && r4.z == 2 && r4.w == 3)
        && (r5 == 1)
        && (r6.x == 0 && r6.y == 1)
        && (r7.x == 0 && r7.y == 1 && r7.z == 2)
        && (r8.x == 0 && r8.y == 1 && r8.z == 2 && r8.w == 3)
        && (bitCountBigShiftU8 == 0 && bitCountBigShiftI8 == 0)
        ;
}
