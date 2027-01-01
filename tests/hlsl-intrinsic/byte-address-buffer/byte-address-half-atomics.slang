// byte-address-half-atomics.slang
// test the atomics on half types.

// Disabled because validation layer doesn't like vector atomics, although nv driver does allow it.
//TEST:SIMPLE(filecheck=SPIRV):-target spirv -entry computeMain -stage compute
// `nvHLSLExtns.h` is not found. The test does not define `NV_SHADER_EXTN_SLOT`, so `slang-test` does not add the NVAPI include path for DXC.
//TEST_INPUT:set tmpBuffer = ubuffer(data=[0 0 0 0], stride=4)
param tmpBuffer : RWByteAddressBuffer;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var originalValue : half;

    // SPIRV: OpAtomicFAddEXT
    // HLSL: NvInterlockedAddFp16x2
    tmpBuffer.InterlockedAddF16(0, 1.0h, originalValue);
    tmpBuffer.InterlockedAddF16(2, 2.0h, originalValue);

    var v : half2 = tmpBuffer.Load<half2>(0);

    // CHECK: 1.0
    outputBuffer[0] = v.x;
    // CHECK: 2.0
    outputBuffer[1] = v.y;
    // CHECK: 0.0
    outputBuffer[3] = originalValue;
}
