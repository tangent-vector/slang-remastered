//TEST:SIMPLE(filecheck=SPIRV):-profile glsl_460+GL_EXT_ray_tracing -stage miss -entry main -target spirv-asm
// SPIRV-DAG: OpCapability RayTracingKHR
// SPIRV-DAG: OpCapability Shader
// SPIRV-DAG: OpExtension "SPV_KHR_ray_tracing"
// SPIRV: OpEntryPoint MissKHR %main "main"

struct ShadowRay
{
    float hitDistance;
};

void main(in out ShadowRay ray)
{
	ray.hitDistance = 10000.0f;
}
