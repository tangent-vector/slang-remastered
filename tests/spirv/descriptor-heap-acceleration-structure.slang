// Regression test for GitHub issues #10671 and #11231.
//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -stage compute -entry computeMain -profile sm_6_6 -capability spvDescriptorHeapEXT -capability spvRayQueryKHR
//TEST:SIMPLE(filecheck=OVERRIDE): -target spirv-asm -stage compute -entry computeMain -profile sm_6_6 -capability spvDescriptorHeapEXT -capability spvRayQueryKHR -spirv-resource-heap-stride 32
//TEST:SIMPLE(filecheck=TOO_SMALL,exit-code=2): -target spirv-asm -stage compute -entry computeMain -profile sm_6_6 -capability spvDescriptorHeapEXT -capability spvRayQueryKHR -spirv-resource-heap-stride 4
// TOO_SMALL-NOT: ArrayStride 4
// TOO_SMALL: error[E57005]: SPIR-V resource heap stride '4' is too small for RaytracingAccelerationStructure descriptor heap entries; expected at least '8' bytes.
// TOO_SMALL-NOT: SPIR-V resource heap stride '4' is too small
// TOO_SMALL-NOT: ArrayStride 4

struct PushConstants
{
    var accelerationStructure : DescriptorHandle<RaytracingAccelerationStructure>;
    var secondaryAccelerationStructure : DescriptorHandle<RaytracingAccelerationStructure>;
    var outputTexture : DescriptorHandle<RWTexture2D<float4>>;
}

func traceRayClosestHit(
    scene : RaytracingAccelerationStructure,
    rayOrigin : float3,
    rayDirection : float3,
    t : out float) -> bool
{
    var ray : RayDesc;
    ray.Origin = rayOrigin;
    ray.TMin = 0.01f;
    ray.Direction = rayDirection;
    ray.TMax = 1e4f;

    var rayQuery : RayQuery<RAY_FLAG_NONE>;
    rayQuery.TraceRayInline(scene, RAY_FLAG_NONE, 0xff, ray);
    rayQuery.Proceed();

    if (rayQuery.CommittedStatus() == COMMITTED_TRIANGLE_HIT)
    {
        t = rayQuery.CommittedRayT();
        return true;
    }

    unused(t);
    return false;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3, @Uniform pushConstants : PushConstants)
{
    // CHECK-DAG: %[[AS_TYPE:[A-Za-z0-9_]+]] = OpTypeAccelerationStructureKHR
    // CHECK-DAG: %[[AS_HEAP_ARRAY:[A-Za-z0-9_]+]] = OpTypeRuntimeArray %[[AS_TYPE]]
    // CHECK-DAG: OpDecorate %[[AS_HEAP_ARRAY]] ArrayStride 8
    // OVERRIDE-DAG: %[[OVERRIDE_AS_TYPE:[A-Za-z0-9_]+]] = OpTypeAccelerationStructureKHR
    // OVERRIDE-DAG: %[[OVERRIDE_AS_HEAP_ARRAY:[A-Za-z0-9_]+]] = OpTypeRuntimeArray %[[OVERRIDE_AS_TYPE]]
    // OVERRIDE-DAG: OpDecorate %[[OVERRIDE_AS_HEAP_ARRAY]] ArrayStride 32
    // CHECK-DAG: OpCapability RayQueryKHR
    // CHECK: OpUntypedAccessChainKHR %_ptr_UniformConstant %[[AS_HEAP_ARRAY]] %slang_resourceHeap
    // CHECK-NEXT: OpLoad %[[AS_TYPE]]
    // CHECK-NOT: OpConvertUToAccelerationStructureKHR
    // CHECK: OpRayQueryInitializeKHR
    var t : float = 0.0;
    traceRayClosestHit(
        RaytracingAccelerationStructure(pushConstants.accelerationStructure),
        float3(0.1, 0.1, 0.0),
        float3(0.0, 0.0, 1.0),
        t);

    var secondaryT : float = 0.0;
    traceRayClosestHit(
        RaytracingAccelerationStructure(pushConstants.secondaryAccelerationStructure),
        float3(0.2, 0.2, 0.0),
        float3(0.0, 0.0, 1.0),
        secondaryT);

    var outputTexture : RWTexture2D<float4> = pushConstants.outputTexture;
    outputTexture[dispatchThreadID.xy] = t + secondaryT;
}
