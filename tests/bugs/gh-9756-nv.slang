// Test for issues #9756 and #9936: SER NV/EXT capability hierarchy fix.
// Verify that using NV capability emits NV instructions and produces no warnings.

//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -capability spvShaderInvocationReorderNV -entry main -stage raygeneration -line-directive-mode none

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

    // Test accessor functions emit NV opcodes (not EXT)
    var tmin : float = hitObj.GetRayTMin();
    var origin : float3 = hitObj.GetWorldRayOrigin();
    var direction : float3 = hitObj.GetWorldRayDirection();

    // CHECK: OpCapability ShaderInvocationReorderNV
    // CHECK: OpExtension "SPV_NV_shader_invocation_reorder"
    // CHECK: OpTypeHitObjectNV
    // CHECK: OpHitObjectTraceRayNV
    // CHECK: OpHitObjectGetRayTMinNV
    // CHECK: OpHitObjectGetWorldRayOriginNV
    // CHECK: OpHitObjectGetWorldRayDirectionNV
    // CHECK-NOT: OpHitObjectTraceRayEXT
    // CHECK-NOT: OpTypeHitObjectEXT
}
