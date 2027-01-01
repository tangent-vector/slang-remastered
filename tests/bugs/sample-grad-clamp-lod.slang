//TEST:SIMPLE(filecheck=SPIRV):-profile sm_6_3 -stage miss -entry main -target spirv-asm
// SPIRV-DAG: OpCapability MinLod
// SPIRV-DAG: OpCapability RayTracingKHR
// SPIRV-DAG: OpCapability Shader
// SPIRV-DAG: OpExtension "SPV_KHR_ray_tracing"
// SPIRV: OpEntryPoint MissKHR %main "main"
// SPIRV-DAG: OpDecorate %t2D Binding 0
// SPIRV-DAG: OpDecorate %t2D DescriptorSet 0
// SPIRV-DAG: OpDecorate %samplerState Binding 1
// SPIRV-DAG: OpDecorate %samplerState DescriptorSet 0

param t2D : Texture2DArray;
param samplerState : SamplerState;

struct ShadowRay
{
    var hitDistance : float;
}

[shader("miss")]
entry_point main(ray : inout ShadowRay)
{
    var uv : float3 = float3(ray.hitDistance * 0.2, ray.hitDistance * 0.3f, 0.2f);
    
    var val : float4 = t2D.SampleGrad(samplerState, uv, float2(0,0), float2(0,0), 0, 0.5f);   
    
    ray.hitDistance = dot(val, val);
}
