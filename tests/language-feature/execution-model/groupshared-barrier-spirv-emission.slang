// Test SPIRV emission of groupshared memory and barrier operations.
// From the docs: "Related barriers include GroupMemoryBarrier()
// and GroupMemoryBarrierWithGroupSync()."
//
// Verifies that groupshared variables emit as Workgroup storage class,
// and barriers emit correct OpControlBarrier instructions.

//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -stage compute -entry computeMain

@Group var sharedArray : float[64];

param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(64, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3, [SystemValue("GroupIndex")] idx : uint)
{
    // Write to groupshared
    sharedArray[idx] = float(idx);

    // Verify groupshared uses Workgroup storage class
    // CHECK: Workgroup

    // GroupMemoryBarrierWithGroupSync should emit OpControlBarrier
    // CHECK: OpControlBarrier
    GroupMemoryBarrierWithGroupSync();

    // Read neighbor's value
    var neighbor : uint = (idx + 1u) % 64u;
    var val : float = sharedArray[neighbor];

    // GroupMemoryBarrier (without sync) emits OpMemoryBarrier
    // CHECK: OpMemoryBarrier
    GroupMemoryBarrier();

    // Access shared memory after barrier to prevent dead-code elimination
    output[idx] = val + sharedArray[idx];
}
