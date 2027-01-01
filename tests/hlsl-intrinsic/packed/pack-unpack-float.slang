//TEST:SIMPLE(filecheck=CHECK_SPV): -target spirv

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):-output-using-type

// 16 bit variants are not supported by WGSL.
// Debug info for inlining errors can be given out, so disable them for this test.

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

func verifyResult<T: IFloat>(expected : T, actual : T, tolerance : T) -> bool
{
    return (expected - tolerance) <= actual && actual <= (expected + tolerance);
}

func verifyResultVector<T: IFloat, let N: int>(expected : vector<T, N>, actual : vector<T, N>, tolerance : T = T(0.01)) -> bool
{
    var isValid : bool = true;
    for (var i : int = 0; i < N; ++i)
        isValid = isValid && verifyResult(expected[i], actual[i], tolerance);
    return isValid;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var index : uint = 0U;

    //
    // Unorm4x8
    //
    // CHECK_SPV: OpExtInst{{.*}} PackUnorm4x8
    // CHECK_SPV: OpExtInst{{.*}} UnpackUnorm4x8
    //
    // CHECK_GLSL: (unpackUnorm4x8
    // CHECK_GLSL: (packUnorm4x8
    //
    // CHECK_METAL: unpack_unorm4x8_to_float
    // CHECK_METAL: pack_float_to_unorm4x8
    // CHECK_METAL: unpack_unorm4x8_to_half
    // CHECK_METAL: pack_half_to_unorm4x8
    //
    // CHECK_WGSL: (unpack4x8unorm
    // CHECK_WGSL: (pack4x8unorm
    //
    var unorm4x8Expected : float4 = float4(0.777, 0.233, 0.931, 0.777);
    var unorm4x8Packed : uint = packUnorm4x8(unorm4x8Expected);
    var unorm4x8Actual : float4 = unpackUnorm4x8ToFloat(unorm4x8Packed);
    // BUF: 1
    outputBuffer[index++] = verifyResultVector(unorm4x8Expected, unorm4x8Actual);

    var unorm4x8HalfExpected : half4 = half4(0.123h, 0.456h, 0.789h, 0.321h);
    var unorm4x8HalfPacked : uint = packUnorm4x8(unorm4x8HalfExpected);
    var unorm4x8HalfActual : half4 = unpackUnorm4x8ToHalf(unorm4x8HalfPacked);
    // BUF-NEXT: 1
    outputBuffer[index++] = verifyResultVector(unorm4x8HalfExpected, unorm4x8HalfActual);

    //
    // Snorm4x8
    //
    // CHECK_SPV: OpExtInst{{.*}} PackSnorm4x8
    // CHECK_SPV: OpExtInst{{.*}} UnpackSnorm4x8
    //
    // CHECK_GLSL: (unpackSnorm4x8
    // CHECK_GLSL: (packSnorm4x8
    //
    // CHECK_METAL: unpack_snorm4x8_to_float
    // CHECK_METAL: pack_float_to_snorm4x8
    // CHECK_METAL: unpack_snorm4x8_to_half
    // CHECK_METAL: pack_half_to_snorm4x8
    //
    // CHECK_WGSL: (unpack4x8snorm
    // CHECK_WGSL: (pack4x8snorm
    //
    var snorm4x8Expected : float4 = float4(-0.500, 0.250, -0.750, 0.999);
    var snorm4x8Packed : uint = packSnorm4x8(snorm4x8Expected);
    var snorm4x8Actual : float4 = unpackSnorm4x8ToFloat(snorm4x8Packed);
    // BUF-NEXT: 1
    outputBuffer[index++] = verifyResultVector(snorm4x8Expected, snorm4x8Actual);

    var snorm4x8HalfExpected : half4 = half4(-0.333h, 0.666h, -1.000h, 0.500h);
    var snorm4x8HalfPacked : uint = packSnorm4x8(snorm4x8HalfExpected);
    var snorm4x8HalfActual : half4 = unpackSnorm4x8ToHalf(snorm4x8HalfPacked);
    // BUF-NEXT: 1
    outputBuffer[index++] = verifyResultVector(snorm4x8HalfExpected, snorm4x8HalfActual);

    //
    // Unorm2x16
    //
    // CHECK_SPV: OpExtInst{{.*}} PackUnorm2x16
    // CHECK_SPV: OpExtInst{{.*}} UnpackUnorm2x16
    //
    // CHECK_GLSL: (unpackUnorm2x16
    // CHECK_GLSL: (packUnorm2x16
    //
    // CHECK_METAL: unpack_unorm2x16_to_float
    // CHECK_METAL: pack_float_to_unorm2x16
    // CHECK_METAL: unpack_unorm2x16_to_half
    // CHECK_METAL: pack_half_to_unorm2x16
    //
    // CHECK_WGSL: (unpack2x16unorm
    // CHECK_WGSL: (pack2x16unorm
    //
    var unorm2x16Expected : float2 = float2(0.1234, 0.8765);
    var unorm2x16Packed : uint = packUnorm2x16(unorm2x16Expected);
    var unorm2x16Actual : float2 = unpackUnorm2x16ToFloat(unorm2x16Packed);
    // BUF-NEXT: 1
    outputBuffer[index++] = verifyResultVector(unorm2x16Expected, unorm2x16Actual);

    var unorm2x16HalfExpected : half2 = half2(0.7777h, 0.7777h);
    var unorm2x16HalfPacked : uint = packUnorm2x16(unorm2x16HalfExpected);
    var unorm2x16HalfActual : half2 = unpackUnorm2x16ToHalf(unorm2x16HalfPacked);
    // BUF-NEXT: 1
    outputBuffer[index++] = verifyResultVector(unorm2x16HalfExpected, unorm2x16HalfActual);

    //
    // Snorm2x16
    //
    // CHECK_SPV: OpExtInst{{.*}} UnpackSnorm2x16
    // CHECK_SPV: OpExtInst{{.*}} PackSnorm2x16
    //
    // CHECK_GLSL: (unpackSnorm2x16
    // CHECK_GLSL: (packSnorm2x16
    //
    // CHECK_METAL: unpack_snorm2x16_to_float
    // CHECK_METAL: pack_float_to_snorm2x16
    // CHECK_METAL: unpack_snorm2x16_to_half
    // CHECK_METAL: pack_half_to_snorm2x16
    //
    // CHECK_WGSL: (unpack2x16snorm
    // CHECK_WGSL: (pack2x16snorm
    //
    var snorm2x16Expected : float2 = float2(-0.4444, 0.8888);
    var snorm2x16Packed : uint = packSnorm2x16(snorm2x16Expected);
    var snorm2x16Actual : float2 = unpackSnorm2x16ToFloat(snorm2x16Packed);
    // BUF-NEXT: 1
    outputBuffer[index++] = verifyResultVector(snorm2x16Expected, snorm2x16Actual);

    var snorm2x16HalfExpected : half2 = half2(-0.9999h, 0.3333h);
    var snorm2x16HalfPacked : uint = packSnorm2x16(snorm2x16HalfExpected);
    var snorm2x16HalfActual : half2 = unpackSnorm2x16ToHalf(snorm2x16HalfPacked);
    // BUF-NEXT: 1
    outputBuffer[index++] = verifyResultVector(snorm2x16HalfExpected, snorm2x16HalfActual);

    //
    // Half2x16
    //
    // CHECK_SPV: OpExtInst{{.*}} UnpackHalf2x16
    // CHECK_SPV: OpExtInst{{.*}} PackHalf2x16
    //
    // CHECK_GLSL: (unpackHalf2x16
    // CHECK_GLSL: (packHalf2x16
    //
    // CHECK_WGSL: (unpack2x16float
    // CHECK_WGSL: (pack2x16float
    //
    var half2x16Expected : float2 = float2(130.32, -12.12);
    var half2x16Packed : uint = packHalf2x16(half2x16Expected);
    var half2x16Actual : float2 = unpackHalf2x16ToFloat(half2x16Packed);
    // BUF-NEXT: 1
    outputBuffer[index++] = verifyResultVector(half2x16Expected.x, half2x16Actual.x, 0.1);

    var half2x16HalfExpected : half2 = half2(-2.1111h, 4450.9999h);
    var half2x16HalfPacked : uint = packHalf2x16(half2x16HalfExpected);
    var half2x16HalfActual : half2 = unpackHalf2x16ToHalf(half2x16HalfPacked);
    // BUF-NEXT: 1
    outputBuffer[index++] = verifyResultVector(half2x16HalfExpected, half2x16HalfActual);
}
