// rayquery-compute.slang
//TEST:SIMPLE(filecheck=CHECK): -stage compute -entry main -target spirv-assembly

param accelerationStructure : RaytracingAccelerationStructure;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var rayQuery : RayQuery<RAY_FLAG_NONE>;

	var instanceInclusionMask : uint = 0x00;
	var rayDesc : RayDesc;
	rayQuery.TraceRayInline(accelerationStructure, RAY_FLAG_NONE, instanceInclusionMask, rayDesc);
}

// CHECK: OpCapability RayQueryKHR
// CHECK-NOT: OpCapability RayTracingKHR
// CHECK: OpExtension "SPV_KHR_ray_query"
// CHECK-NOT: OpExtension "SPV_KHR_ray_tracing"
