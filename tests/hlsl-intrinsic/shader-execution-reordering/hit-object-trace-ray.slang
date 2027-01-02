// hit-object-trace-ray.slang

//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry rayGenerationMain -stage raygeneration -profile sm_6_5 -line-directive-mode none -capability spvShaderInvocationReorderNV
//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry rayGenerationMain -stage raygeneration -capability spvShaderInvocationReorderNV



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
        var instanceIndex : uint = hit.GetInstanceIndex();
        var instanceID : uint = hit.GetInstanceID();
        var geometryIndex : uint = hit.GetGeometryIndex();
        var primitiveIndex : uint = hit.GetPrimitiveIndex();
        var clusterID : int = hit.GetClusterID();
        var posRadius : float4 = hit.GetSpherePositionAndRadius();
        var positionsRadii : float2x4 = hit.GetLssPositionsAndRadii();
        var isSphereHit : uint = uint(hit.IsSphereHit());
        var isLssHit : uint = uint(hit.IsLssHit());

        var objSomeValues : SomeValues = hit.GetAttributes<SomeValues>();

        r += instanceIndex;
        r += instanceID;
        r += geometryIndex;
        r += primitiveIndex;
        r += uint(objSomeValues.a);
        r += uint(clusterID);

        r += uint(int(posRadius.x));
        r += uint(int(posRadius.y));
        r += uint(int(posRadius.z));
        r += uint(int(posRadius.w));

        r += int(positionsRadii[0].x);
        r += int(positionsRadii[0].y);
        r += int(positionsRadii[0].z);
        r += int(positionsRadii[0].w);

        r += isSphereHit;
        r += isLssHit;
    }

    return r;
}

[shader("raygeneration")]
entry_point rayGenerationMain()
{
    var launchID : int2 = int2(DispatchRaysIndex().xy);
    var launchSize : int2 = int2(DispatchRaysDimensions().xy);

    var idx : int = launchID.x;

    var someValues : SomeValues = SomeValues(idx, float(idx) * 2.0f);

    var ray : RayDesc;
    ray.Origin = float3(float(idx), 0, 0);
    ray.TMin = 0.01f;
    ray.Direction = float3(0, 1, 0);
    ray.TMax = 1e4f;

    var rayFlags : RAY_FLAG = RAY_FLAG_ACCEPT_FIRST_HIT_AND_END_SEARCH | RAY_FLAG_CULL_BACK_FACING_TRIANGLES;
    var instanceInclusionMask : uint = 0xff;
    var rayContributionToHitGroupIndex : uint = 0;
    var multiplierForGeometryContributionToHitGroupIndex : uint = 4;
    var missShaderIndex : uint = 0;
    // SPIRV: OpHitObjectTraceRayNV
    // CHECK: optixTraverse
    var hit : HitObject = HitObject.TraceRay(scene,
        rayFlags,
        instanceInclusionMask,
        rayContributionToHitGroupIndex,
        multiplierForGeometryContributionToHitGroupIndex,
        missShaderIndex,
        ray,
        someValues);

    outputBuffer[idx] = calcValue(hit);
}
