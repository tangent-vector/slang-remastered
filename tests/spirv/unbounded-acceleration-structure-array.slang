//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry rayGenMain -stage raygeneration

// Test for issue #8902: unbounded arrays of RaytracingAccelerationStructure
// should not emit ArrayStride decoration since acceleration structures are opaque types.

// CHECK: OpCapability RuntimeDescriptorArray
// CHECK: OpCapability RayTracingKHR
// CHECK: OpTypeAccelerationStructureKHR
// CHECK: OpTypeRuntimeArray
// CHECK-NOT: OpDecorate %{{.*}} ArrayStride
// CHECK: OpVariable %{{.*}} UniformConstant

[vk.binding(0, 0)] param kTLAS : RaytracingAccelerationStructure[];

struct RayPayload {
  var color : float3;
}

[shader("raygeneration")]
entry_point rayGenMain() {
  var ray : RayDesc;
  ray.Origin = float3(0, 0, 0);
  ray.Direction = float3(0, 0, 1);
  ray.TMin = 0.1;
  ray.TMax = 100.0;

  var payload : RayPayload = RayPayload(float3(0.0, 0.0, 0.0));

  // Access the unbounded array - should produce valid SPIR-V without ArrayStride
  TraceRay(
    kTLAS[0],
    RAY_FLAG_FORCE_OPAQUE,
    0xff,
    0,
    0,
    0,
    ray,
    payload
  );
}

[shader("miss")]
entry_point missMain(payload : inout RayPayload) {
  payload.color = float3(0.0, 0.0, 0.0);
}