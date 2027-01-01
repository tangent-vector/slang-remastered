// acceleration-structure-in-compute.slang

// Test for using ray-tracing acceleration structures as a shader input
// in non-ray-tracing shader code (that never actually traces rays)

//TEST:SIMPLE(filecheck=SPIRV):-target spirv-asm -stage compute -profile glsl_460+GL_NV_ray_tracing -entry main -DUSE_NV_EXT=1
// SPIRV-DAG: OpCapability Shader
// SPIRV: OpEntryPoint GLCompute %main "main"
// SPIRV-DAG: OpExecutionMode %main LocalSize 1 1 1

param gScene : RaytracingAccelerationStructure;

func helper(a : RaytracingAccelerationStructure, b : int) -> int
{
    return b;
}

[shader("compute")]
entry_point main(
    @Uniform x : RaytracingAccelerationStructure)
{
    helper(x, 1);
}