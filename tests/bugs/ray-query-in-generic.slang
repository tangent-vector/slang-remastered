
//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type -render-feature ray-query

//TEST_INPUT: set scene = AccelerationStructure
param scene : RaytracingAccelerationStructure;

struct Ray
{
    var origin : float3;
    var tMin : float;
    var dir : float3;
    var tMax : float;

    /**
     * Initializes a ray.
     */
    init(origin : float3, dir : float3, tMin : float = 0.0f, tMax : float = 10000.0)
    {
        this.origin = origin;
        this.dir = dir;
        this.tMin = tMin;
        this.tMax = tMax;
    }

    /**
     * Convert to DXR RayDesc.
     */
    func toRayDesc() -> RayDesc { return RayDesc(origin, tMin, dir, tMax); }

    /**
     * Evaluate position on the ray.
     * @param[in] t Ray parameter.
     * @return Returns evaluated position.
     */
    func eval(t : float) -> float3 { return origin + t * dir; }
}

func getCommittedStatus<let Flags : int>(q : RayQuery<Flags>) -> uint
{
    return q.CommittedStatus();
}

func traceSceneVisibilityRayImpl<let Flags : int>(useAlphaTest : bool, q : inout RayQuery<Flags>, ray : Ray, rayFlags : uint, instanceInclusionMask : uint) -> bool
{
    var rayDesc = ray.toRayDesc();
    q.TraceRayInline(
        scene,
        rayFlags,
        0xff,
        rayDesc);
    q.Proceed();
    if (getCommittedStatus(q) == COMMITTED_TRIANGLE_HIT)
    {
        q.CommittedRayT();
        return true;
    }
    return false;
}

func traceSceneVisibilityRay<let UseAlphaTest : int>(ray : Ray, rayFlags : uint, instanceInclusionMask : uint) -> bool
{
    var rayQuery : RayQuery;
    return traceSceneVisibilityRayImpl(false, rayQuery, ray, rayFlags, instanceInclusionMask);
}

//TEST_INPUT:set outputBuffer = out ubuffer(data=[0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain(
    [SystemValue("DispatchThreadID")] threadIdx : uint3)
{
    var ray : Ray = Ray(float3(0.1, 0.1, 0.0), float3(0, 0, 1), 0.1);
    if (traceSceneVisibilityRay<0>(ray, 0, 0xffff))
        outputBuffer[threadIdx.x] = 1.0;
}
