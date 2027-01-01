//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):

import glsl;

//TEST_INPUT:ubuffer(data=[0x12345678], stride=4):name inputBuffer
param inputBuffer : StructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name outputBuffer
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
    var packed : uint = inputBuffer[0];
    var index : uint = 0U;

    //
    // Test GLSL intrinsics for unpacking floating points.
    // Packing intrinsics are tested in `tests/hlsl-intrinsic/packed/pack-unpack-float.slang`.
    //

    var u4x8Expected : float4 = float4(0.4706, 0.3373, 0.2039, 0.0706);
    var u4x8Float : float4 = unpackUnorm4x8(packed);
    // BUF: 1
    outputBuffer[index++] = verifyResultVector(u4x8Expected, u4x8Float);

    var s4x8Expected : float4 = float4(0.9449, 0.6772, 0.4094, 0.1417);
    var s4x8Float : float4 = unpackSnorm4x8(packed);
    // BUF-NEXT: 1
    outputBuffer[index++] = verifyResultVector(s4x8Expected, s4x8Float);

    var u2x16Expected : float2 = float2(0.3377, 0.0711);
    var u2x16Float : float2 = unpackUnorm2x16(packed);
    // BUF-NEXT: 1
    outputBuffer[index++] = verifyResultVector(u2x16Expected, u2x16Float);

    var s2x16Expected : float2 = float2(0.6756, 0.1422);
    var s2x16Float : float2 = unpackSnorm2x16(packed);
    // BUF-NEXT: 1
    outputBuffer[index++] = verifyResultVector(s2x16Expected, s2x16Float);

    var h2x16Expected : float2 = float2(103.5, 0.000757);
    var h2x16Float : float2 = unpackHalf2x16(packed);
    // BUF-NEXT: 1
    outputBuffer[index++] = verifyResultVector(h2x16Expected, h2x16Float);
}
