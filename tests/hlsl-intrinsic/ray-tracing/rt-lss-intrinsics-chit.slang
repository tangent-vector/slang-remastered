// TODO: Remove `no-downstream-validation` when DXC accepts the output. DXC: error : 'nvHLSLExtns.h' file not found
//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -capability spvShaderInvocationReorderNV
//TEST:SIMPLE(filecheck=NO_NV,exit-code=2): -target spirv-asm
//TEST:SIMPLE(filecheck=EXT_ONLY,exit-code=2): -target spirv-asm -capability spvShaderInvocationReorderEXT -restrictive-capability-check
//HLSL: NvRtSphereObjectPositionAndRadius
//HLSL: NvRtLssObjectPositionsAndRadii
//HLSL: NvRtIsSphereHit
//HLSL: NvRtIsLssHit

//NO_NV: error[E41011]: __target_switch has no compatible target
//NO_NV: error[E41011]: __target_switch has no compatible target
//NO_NV: error[E41011]: __target_switch has no compatible target
//NO_NV: error[E41011]: __target_switch has no compatible target
//EXT_ONLY: error[E41013]: entry point uses capabilities not in specified profile
//EXT_ONLY: Missing capabilities are: 'spvShaderInvocationReorderNV'
//SPIRV: HitSpherePositionNV
//SPIRV: HitSphereRadiusNV
//SPIRV: HitLSSPositionsNV
//SPIRV: HitIsSphereNV
//SPIRV: HitIsLSSNV

// Hit object variants
//SPIRV: OpHitObjectGetSpherePositionNV
//SPIRV: OpHitObjectGetSphereRadiusNV
//SPIRV: OpHitObjectGetLSSPositionsNV
//SPIRV: OpHitObjectGetLSSRadiiNV
//SPIRV: OpHitObjectIsSphereHitNV
//SPIRV: OpHitObjectIsLSSHitNV

struct RayPayload
{
    var color : float4;
    var lssData : float2x4;
    var isSphere : bool;
    var isLss : bool;
}

[shader("closesthit")]
entry_point closestHitShaderLss(payload : inout RayPayload, attr : BuiltInTriangleIntersectionAttributes)
{
    // Test TraceRay API functions
    payload.color = GetSpherePositionAndRadius();
    payload.lssData = GetLssPositionsAndRadii();
    payload.isSphere = IsSphereHit();
    payload.isLss = IsLssHit();

    // Test HitObject API functions
    var hitObj : HitObject;
    var sphereData : float4 = hitObj.GetSpherePositionAndRadius();
    var lssData : float2x4 = hitObj.GetLssPositionsAndRadii();
    var isSphereHit : bool = hitObj.IsSphereHit();
    var isLssHit : bool = hitObj.IsLssHit();
}
