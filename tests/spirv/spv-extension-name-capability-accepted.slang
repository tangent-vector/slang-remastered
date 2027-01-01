// A capability may still be spelled as the SPIR-V extension name, `SPV_*`, for backward
// compatibility. The `spv<Feature>` spelling is the one users are meant to write and is the one
// listed by `-h`, but the `SPV_*` spelling is accepted silently and behaves identically.
//
// `SPV_KHR_cooperative_matrix` inherits a SPIR-V 1.6 floor and the Vulkan memory model, so both
// spellings must produce the same module header and declare the same capability.

//TEST:SIMPLE(filecheck=EXT): -target spirv-asm -capability SPV_KHR_cooperative_matrix -entry main -stage compute
//TEST:SIMPLE(filecheck=EXT): -target spirv-asm -profile spirv_1_6+SPV_KHR_cooperative_matrix -entry main -stage compute
//TEST:SIMPLE(filecheck=EXT): -target spirv-asm -capability spvCooperativeMatrixKHR -entry main -stage compute

//EXT-NOT: warning
//EXT-DAG: ; Version: 1.6
//EXT-DAG: OpCapability VulkanMemoryModel

param outBuf : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] tid : uint3)
{
    outBuf[tid.x] = 5;
}
