// closesthit.slang

//TEST:SIMPLE(filecheck=SPIRV): -stage anyhit -entry main -target spirv -O3

struct SphereHitAttributes
{
    var normal : float3;
}


struct ShadowRay
{
    var hitDistance : float4;
    var dummyOut : float3;
}

struct Params
{
    var alphaMap : Texture2D<float>;
    var sampler : SamplerState;
    var mode : int;
}
param gParams : ParameterBlock<Params>;

[shader("anyhit")]
entry_point main(
    attributes : SphereHitAttributes,
    ioPayload : inout ShadowRay)
{
    if(gParams.mode != 0)
    {
        var val : float = gParams.alphaMap.SampleLevel(
            gParams.sampler,
            attributes.normal.xy, 0);
        if(val > 0)
        {
            AcceptHitAndEndSearch();
        }
        else
        {
            IgnoreHit();
        }
    }

    var index : uint = 0U;
    ioPayload.dummyOut = HitTriangleVertexPosition(index);

    index = 1U;
    ioPayload.dummyOut += HitTriangleVertexPosition(index);

    index = 2U;
    ioPayload.dummyOut += HitTriangleVertexPosition(index);
}

// SPIRV-DAG: OpCapability RayTracing
// SPIRV-DAG: OpCapability RayTracingPositionFetchKHR
// SPIRV: OpEntryPoint
// SPIRV: BuiltIn HitTriangleVertexPositionsKHR
// SPIRV: OpTypePointer HitAttribute{{NV|KHR}}
// SPIRV: OpVariable{{.*}}HitAttribute{{NV|KHR}}
// SPIRV: OpIgnoreIntersectionKHR
// SPIRV: OpTerminateRayKHR
// SPIRV-DAG: %{{.*}} = OpAccessChain %{{.*}} %{{.*}} %{{.*}}
// SPIRV-DAG: %{{.*}} = OpAccessChain %{{.*}} %{{.*}} %{{.*}}
// SPIRV-DAG: %{{.*}} = OpAccessChain %{{.*}} %{{.*}} %{{.*}}

// GL_SPIRV-DAG: OpCapability RayTracing
// GL_SPIRV-DAG: OpCapability RayTracingPositionFetchKHR
// GL_SPIRV: OpEntryPoint
// GL_SPIRV: BuiltIn HitTriangleVertexPositionsKHR
// GL_SPIRV-DAG: OpTypePointer HitAttribute{{NV|KHR}}
// GL_SPIRV: OpTerminateRayKHR
// GL_SPIRV: OpIgnoreIntersectionKHR
// GL_SPIRV-DAG: %{{.*}} = OpAccessChain %{{.*}} %{{.*}} %{{.*}}
// GL_SPIRV-DAG: %{{.*}} = OpAccessChain %{{.*}} %{{.*}} %{{.*}}
// GL_SPIRV-DAG: %{{.*}} = OpAccessChain %{{.*}} %{{.*}} %{{.*}}
