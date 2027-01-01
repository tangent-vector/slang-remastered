//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHK):
//TODO: metal is currently failing even with emulation, investigate.
// No support for uint16_t on fxc - we need SM6.2 and dxil to use uint16_t with d3d12
// https://docs.microsoft.com/en-us/windows/win32/direct3dhlsl/hlsl-shader-model-6-0-features-for-direct3d-12
// wgpu only has 32-bit support, so we do not try and test it here

//CHK:1

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var r1 : uint = countbits(uint16_t(0b1U) << 8);
    var r2 : uint2 = countbits(uint16_t2(uint16_t(0b0U) << 8, uint16_t(0b1U) << 8));
    var r3 : uint3 = countbits(uint16_t3(uint16_t(0b0U) << 8, uint16_t(0b1U) << 8, uint16_t(0b11U) << 8));
    var r4 : uint4 = countbits(uint16_t4(uint16_t(0b0U) << 8, uint16_t(0b1U) << 8, uint16_t(0b11U) << 8, uint16_t(0b111U) << 8));

    var r5 : uint = countbits(int16_t(0b1) << 8);
    var r6 : uint2 = countbits(int16_t2(int16_t(0b0) << 8, int16_t(0b1) << 8));
    var r7 : uint3 = countbits(int16_t3(int16_t(0b0) << 8, int16_t(0b1) << 8, int16_t(0b11) << 8));
    var r8 : uint4 = countbits(int16_t4(int16_t(0b0) << 8, int16_t(0b1) << 8, int16_t(0b11) << 8, int16_t(0b111) << 8));

    var smallShiftU16 : uint16_t = uint16_t(0b1110) << 15;
    var smallShiftI16 : int16_t = int16_t(0b11110) << 15;

    var bitCountBigShiftU16 : uint = countbits(smallShiftU16);
    var bitCountBigShiftI16 : uint = countbits(smallShiftI16);

    outputBuffer[0] = true
        && (r1 == 1)
        && (r2.x == 0 && r2.y == 1)
        && (r3.x == 0 && r3.y == 1 && r3.z == 2)
        && (r4.x == 0 && r4.y == 1 && r4.z == 2 && r4.w == 3)
        && (r5 == 1)
        && (r6.x == 0 && r6.y == 1)
        && (r7.x == 0 && r7.y == 1 && r7.z == 2)
        && (r8.x == 0 && r8.y == 1 && r8.z == 2 && r8.w == 3)
        && (bitCountBigShiftU16 == 0 && bitCountBigShiftI16 == 0)
        ;
}
