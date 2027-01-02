// hit-object-make-motion-hit.slang

//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -entry rayGenerationMain -stage raygeneration -capability spvShaderInvocationReorderMotionNV

// SPIRV-DAG: OpExtension "SPV_NV_ray_tracing_motion_blur"
// SPIRV-DAG: OpCapability RayTracingMotionBlurNV
// SPIRV-DAG: OpExtension "SPV_NV_shader_invocation_reorder"
// SPIRV-DAG: OpCapability ShaderInvocationReorderNV

//TEST_INPUT: set scene = AccelerationStructure
param scene : RaytracingAccelerationStructure;

//TEST_INPUT:set outputBuffer = out ubuffer(data=[0, 0, 0, 0], stride=4)
param outputBuffer : RWStructuredBuffer<uint>;

struct SomeValues
{
    var a : int;
    var b : float;
}

func calcValue(hit : HitObject) -> uint
{
    var r : uint = 0;

    if (hit.IsHit())
    {
        var attrs : SomeValues = hit.GetAttributes<SomeValues>();
        r += uint(attrs.a);
    }

    return r;
}

[shader("raygeneration")]
entry_point rayGenerationMain()
{
    var idx : int = DispatchRaysIndex().x;

    var attrs : SomeValues = SomeValues(idx, float(idx) * 2.0f);

    var ray : RayDesc;
    ray.Origin = float3(float(idx), 0, 0);
    ray.TMin = 0.01f;
    ray.Direction = float3(0, 1, 0);
    ray.TMax = 1e4f;

    var hitKind : uint = 0;
    var rayContributionToHitGroupIndex : uint = 0;
    var multiplierForGeometryContributionToHitGroupIndex : uint = 4;
    var currentTime : float = float(idx) / 4.0f;

    // SPIRV-DAG: OpHitObjectRecordHitMotionNV
    var computedIndexHit : HitObject = HitObject.MakeMotionHit(
        scene,
        idx,
        idx * 2,
        idx * 3,
        hitKind,
        rayContributionToHitGroupIndex,
        multiplierForGeometryContributionToHitGroupIndex,
        ray,
        currentTime,
        attrs);

    // SPIRV-DAG: OpHitObjectRecordHitWithIndexMotionNV
    var explicitIndexHit : HitObject = HitObject.MakeMotionHit(
        0,
        scene,
        idx,
        idx * 2,
        idx * 3,
        hitKind,
        ray,
        currentTime,
        attrs);

    outputBuffer[idx] = calcValue(computedIndexHit) + calcValue(explicitIndexHit);
}
