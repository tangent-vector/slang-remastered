//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type -render-feature ray-query

//TEST_INPUT: set scene = AccelerationStructure
param scene : RaytracingAccelerationStructure;

//TEST_INPUT:set outputBuffer = out ubuffer(data=[0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

func traceRayClosestHit(
    rayOrigin : float3,
    rayDir : float3,
    t : out float) -> bool
{
    var ray : RayDesc;
    ray.Origin = rayOrigin;
    ray.TMin = 0.01f;
    ray.Direction = rayDir;
    ray.TMax = 1e4f;
    var q : RayQuery<RAY_FLAG_NONE>;
    let rayFlags = RAY_FLAG_NONE;

    q.TraceRayInline(
        scene,
        rayFlags,
        0xff,
        ray);

    q.Proceed();
    if(q.CommittedStatus() == COMMITTED_TRIANGLE_HIT)
    {
        t = q.CommittedRayT();
        //primitiveIndex = q.CommittedPrimitiveIndex();
        return true;
    }
    unused(t);
    return false;
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain(
    [SystemValue("DispatchThreadID")] threadIdx : uint3)
{
    var t : float = 0.0;
    traceRayClosestHit(float3(0.1, 0.1, 0.0), float3(0,0,1), t);
    outputBuffer[threadIdx.x] = t;
}