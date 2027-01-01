// Reproducer-based regression test for:
// https://github.com/shader-slang/slang/issues/10774
//
// This variant uses the same concrete non-copyable `RayQuery` return type in both
// the interface requirement and the satisfying method. It should compile, but
// currently fails during interface conformance checking.

//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -stage compute -entry computeMain -O3

// CHECK: OpCapability RayQueryKHR
// CHECK: OpRayQueryInitializeKHR
// CHECK: OpRayQueryProceedKHR

interface IRayQueryProvider
{
    func traceRay(ray : RayDesc) -> RayQuery<RAY_FLAG_FORCE_NON_OPAQUE>;
}

struct TestAccelerationStructure : IRayQueryProvider
{
    var accelerationStructure : RaytracingAccelerationStructure;

    func traceRay(ray : RayDesc) -> RayQuery<RAY_FLAG_FORCE_NON_OPAQUE>
    {
        var rq : RayQuery<RAY_FLAG_FORCE_NON_OPAQUE>;
        rq.TraceRayInline(accelerationStructure, RAY_FLAG_FORCE_NON_OPAQUE, 0xFF, ray);
        return rq;
    }
}

func trace<T : IRayQueryProvider>(accelerationStructure : T) -> uint
{
    var ray : RayDesc;
    ray.Origin = float3(0.0, 0.0, 0.0);
    ray.Direction = float3(0.0, 0.0, 1.0);
    ray.TMin = 0.0;
    ray.TMax = 1e30;

    var rq : RayQuery<RAY_FLAG_FORCE_NON_OPAQUE> = accelerationStructure.traceRay(ray);
    while (rq.Proceed())
    {
    }
    return uint(rq.CommittedStatus());
}

param scene : RaytracingAccelerationStructure;
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var accelerationStructure : TestAccelerationStructure;
    accelerationStructure.accelerationStructure = scene;
    outputBuffer[dispatchThreadID.x] = trace(accelerationStructure);
}
