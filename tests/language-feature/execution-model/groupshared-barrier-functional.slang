// Test groupshared memory with GroupMemoryBarrierWithGroupSync.
// Threads write to groupshared array, synchronize, then read neighbor's value.
// This verifies the thread group execution model from the docs:
// "All threads within a thread group execute on the same set of execution resources.
//  This allows a thread group to share local memory allocated with the groupshared attribute."

// Functional test requires GPU (barriers not available on CPU target)
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
// Emission test verifiable without GPU

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)

param outputBuffer : RWStructuredBuffer<int>;

@Group var sharedData : int[4];

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3, [SystemValue("GroupIndex")] idx : uint)
{
    // Each thread writes its own index
    sharedData[idx] = int(idx) * 10;

    // Barrier ensures all writes are visible
    GroupMemoryBarrierWithGroupSync();

    // Each thread reads the *next* thread's value (wrapping)
    var neighborIdx : int = (int(idx) + 1) % 4;
    outputBuffer[idx] = sharedData[neighborIdx];
}

// EMIT: groupshared
// EMIT: GroupMemoryBarrierWithGroupSync

// Thread 0 reads sharedData[1] = 10
// Thread 1 reads sharedData[2] = 20
// Thread 2 reads sharedData[3] = 30
// Thread 3 reads sharedData[0] = 0
// CHECK: 10
// CHECK: 20
// CHECK: 30
// CHECK: 0
