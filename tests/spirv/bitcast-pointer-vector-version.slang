// Test that pointer<->vector bitcasts use OpBitcast directly only in SPIR-V 1.5+
// Per SPIR-V spec: OpBitcast can handle pointer <-> vector<32-bit integer> bitcasts
// but only in SPIR-V 1.5 or later

//TEST:SIMPLE(filecheck=CHECK_SPIRV15): -target spirv
//TEST:SIMPLE(filecheck=CHECK_SPIRV14): -target spirv -profile spirv_1_4

// With SPIR-V 1.5+, pointer->vector<uint2> should use OpBitcast directly
// A 64-bit pointer can be cast to uint2 (2×32 = 64 bits)
//CHECK_SPIRV15-DAG: OpBitcast %v2uint %
//CHECK_SPIRV15-DAG: OpBitcast %_ptr_PhysicalStorageBuffer_float %

// With SPIR-V 1.4, pointer->vector<uint2> should NOT use OpBitcast directly
// Instead, it should be lowered
//CHECK_SPIRV14-NOT: OpBitcast %v2uint %.*_ptr

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=OUT):-output-using-type -capability vk_mem_model

//TEST_INPUT: set inputPtr = ubuffer(data=[1073741824 1077936128 1082130432], stride=4);
param inputPtr : float*;

//TEST_INPUT: ubuffer(data=[0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

// OUT: 1073741824
// OUT: 1077936128

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3)
{
    // Test pointer -> vector<uint2> bitcast (should use OpBitcast in SPIR-V 1.5+)
    var vec2 : uint2 = bit_cast<uint2>(inputPtr);

    // Extract the pointer value back and use it
    var ptr_restored : float* = bit_cast<float*>(vec2);
    outputBuffer[0] = asuint(ptr_restored[0]);
    outputBuffer[1] = asuint(ptr_restored[1]);
}
