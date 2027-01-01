//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -entry main -profile sm_5_0
// CHECK: error[E36116]
struct RayPayload
{
    var data : uint;
}

param sceneBVH : RaytracingAccelerationStructure;
param outputBuffer : RWStructuredBuffer<uint>;
[shader("compute_fragment")]
entry_point main()
{
    outputBuffer[0] = 0;
}
