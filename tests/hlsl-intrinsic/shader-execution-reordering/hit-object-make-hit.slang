// hit-object-make-hit.slang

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
    // SPIRV-DAG: OpHitObjectIsHitNV
    // SPIRV-DAG: OpHitObjectGetInstanceCustomIndexNV
    // SPIRV-DAG: OpHitObjectGetInstanceIdNV
    // SPIRV-DAG: OpHitObjectGetGeometryIndexNV
    // SPIRV-DAG: OpHitObjectGetPrimitiveIndexNV
    // SPIRV-DAG: OpHitObjectGetHitKindNV
    // SPIRV-DAG: OpHitObjectIsMissNV
    var r : uint = 0;

    if (hit.IsHit())
    {
        var instanceIndex : uint = hit.GetInstanceIndex();
        var instanceID : uint = hit.GetInstanceID();
        var geometryIndex : uint = hit.GetGeometryIndex();
        var primitiveIndex : uint = hit.GetPrimitiveIndex();
        var hitKind : uint = hit.GetHitKind();

        r += hitKind;
        r += instanceIndex;
        r += instanceID;
        r += geometryIndex;
        r += primitiveIndex;

        var ray : RayDesc = hit.GetRayDesc();

        r += uint(ray.TMin > 0);
        r += uint(ray.TMax < ray.TMin);

        var objSomeValues : SomeValues = hit.GetAttributes<SomeValues>();

        r += uint(objSomeValues.a);
    }
    else if (hit.IsMiss())
    {
        r += 1;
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

    var hitKind : uint = 0;

    var r : uint = 0;
    {
        // SPIRV-DAG: OpHitObjectRecordHitNV
        var hit : HitObject = HitObject.MakeHit(0, scene, idx, idx * 2, idx * 3, hitKind, ray, someValues);

        r = calcValue(hit);
    }

    {
        var rayContributionToHitGroupIndex : int = 0;
        var multiplierForGeometryContributionToHitGroupIndex : int = 4;

        var hit : HitObject = HitObject.MakeHit(scene,
            idx,
            idx * 2,
            idx * 3,
            hitKind,
            rayContributionToHitGroupIndex,
            multiplierForGeometryContributionToHitGroupIndex,
            ray,
            someValues);

        r += calcValue(hit);
    }

    outputBuffer[idx] = r;
}
