//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main -profile sm_5_0

// Our code does not warn here since we specify profile 'sm_5_0' and a raygen shader.
// raygen implicitly uses "raygen + raytracing" capabilities
//CHECK: warning[E36113]
struct RayPayload
{
    var data : uint;
}

param sceneBVH : RaytracingAccelerationStructure;
param outputBuffer : RWStructuredBuffer<uint>;
[shader("_raygen")]
entry_point main()
{
    var ray : RayDesc;
    ray.Origin = float3(0,0,0);
    ray.Direction = float3(0,0,0);
    ray.TMin = 0.001;
    ray.TMax = 10000.0;
    var payload : RayPayload = RayPayload();
    TraceRay(sceneBVH, RAY_FLAG_NONE, ~0, 0, 0, 0, ray, payload);

    outputBuffer[0] = payload.data;
}
