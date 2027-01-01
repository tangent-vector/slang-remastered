// Test for issues #9756 and #9936: SER NV/EXT capability hierarchy fix.
// Verify that using EXT capability emits EXT instructions and NOT NV instructions.

//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -capability spvShaderInvocationReorderEXT -entry main -stage raygeneration -line-directive-mode none

struct Payload
{
    var data : uint;
}

param tlas : RaytracingAccelerationStructure;

[shader("raygeneration")]
entry_point main()
{
    var ray : RayDesc;
    ray.Origin = float3(0.0);
    ray.Direction = float3(0.0, 0.0, 1.0);
    ray.TMin = 0.0;
    ray.TMax = 1e30;

    var payload : Payload;
    var hitObj : HitObject = HitObject.TraceRay(tlas, 0, 0xFF, 0, 0, 0, ray, payload);

    // CHECK: OpCapability ShaderInvocationReorderEXT
    // CHECK: OpExtension "SPV_EXT_shader_invocation_reorder"
    // CHECK: OpTypeHitObjectEXT
    // CHECK: OpHitObjectTraceRayEXT
    // CHECK-NOT: OpHitObjectTraceRayNV
    // CHECK-NOT: OpTypeHitObjectNV
}
