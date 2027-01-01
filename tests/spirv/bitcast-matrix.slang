// Test that matrix types do NOT use OpBitcast per SPIR-V spec
// Per spec: OpBitcast only allows "scalar or vector of numerical type"

//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK-NOT: OpBitcast %mat4v4float
// CHECK-NOT: OpBitcast %mat3v3float
// CHECK-NOT: OpBitcast %mat2v2float

// CHECK-DAG: OpBitcast %float
// CHECK-DAG: OpCompositeExtract

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=OUT):-output-using-type

//TEST_INPUT:ubuffer(data=[1065353216 1073741824 1077936128 1082130432 1084227584 1086324736 1088421888 1090519040 1091567616 1092616192 1093664768 1094713344 1095761920 1096810496 1097859072 1098907648], stride=4):name=inputBuffer
param inputBuffer : RWStructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

// OUT: 1065353216
// OUT: 1065353216
// OUT: 1065353216

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3)
{
    // Use input data to prevent constant folding

    // Test: float4x4 matrix bitcast
    // Construct a matrix-like structure using uint values
    var umat4x4 : uint4x4;
    umat4x4[0] = uint4(inputBuffer[0], inputBuffer[1], inputBuffer[2], inputBuffer[3]);
    umat4x4[1] = uint4(inputBuffer[4], inputBuffer[5], inputBuffer[6], inputBuffer[7]);
    umat4x4[2] = uint4(inputBuffer[8], inputBuffer[9], inputBuffer[10], inputBuffer[11]);
    umat4x4[3] = uint4(inputBuffer[12], inputBuffer[13], inputBuffer[14], inputBuffer[15]);

    var fmat4x4 : float4x4 = bit_cast<float4x4>(umat4x4);

    // Test: float3x3 matrix bitcast
    var umat3x3 : uint3x3;
    umat3x3[0] = uint3(inputBuffer[0], inputBuffer[1], inputBuffer[2]);
    umat3x3[1] = uint3(inputBuffer[3], inputBuffer[4], inputBuffer[5]);
    umat3x3[2] = uint3(inputBuffer[6], inputBuffer[7], inputBuffer[8]);

    var fmat3x3 : float3x3 = bit_cast<float3x3>(umat3x3);

    // Test: float2x2 matrix bitcast
    var umat2x2 : uint2x2;
    umat2x2[0] = uint2(inputBuffer[0], inputBuffer[1]);
    umat2x2[1] = uint2(inputBuffer[2], inputBuffer[3]);

    var fmat2x2 : float2x2 = bit_cast<float2x2>(umat2x2);

    // Store results to prevent optimization
    outputBuffer[0] = asuint(fmat4x4[0][0]);
    outputBuffer[1] = asuint(fmat3x3[0][0]);
    outputBuffer[2] = asuint(fmat2x2[0][0]);
}
