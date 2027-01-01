//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry main -stage raygeneration -profile sm_6_5

// Our code compiles here since 'raygeneration' stage implies 'raygen+raytracing' capabilities
//CHECK-NOT: warning[E36113]
//CHECK: main
struct RayPayload
{
    var data : uint;
}

param sceneBVH : RaytracingAccelerationStructure;
param outputBuffer : RWStructuredBuffer<uint>;

[shader("raygeneration")]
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
