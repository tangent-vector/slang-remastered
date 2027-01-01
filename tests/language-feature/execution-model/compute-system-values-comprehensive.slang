// Test compute shader system values across multiple dispatch groups.
// Uses [numthreads(2,2,2)] with a 2x2x2 group dispatch, producing a
// 4x4x4 thread grid. This covers non-zero SV_GroupID values in every
// dimension and verifies:
//   SV_DispatchThreadID == SV_GroupID * numthreads + SV_GroupThreadID
//   SV_GroupIndex == x + y*Nx + z*Nx*Ny == x + y*2 + z*4

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -compute-dispatch 2,2,2
//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4)

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(2, 2, 2)]
entry_point computeMain(
    [SystemValue("DispatchThreadID")] dispatchId : uint3,
    [SystemValue("GroupThreadID")] groupThreadId : uint3,
    [SystemValue("GroupID")] groupId : uint3,
    [SystemValue("GroupIndex")] groupIndex : uint)
{
    var expectedDispatchId : uint3 = groupId * uint3(2, 2, 2) + groupThreadId;
    var expectedGroupIndex : uint = groupThreadId.x + groupThreadId.y * 2 + groupThreadId.z * 4;
    var linearDispatchIndex : uint = dispatchId.x + dispatchId.y * 4 + dispatchId.z * 16;

    var idsMatch : bool = all(dispatchId == expectedDispatchId);
    var groupIndexMatches : bool = groupIndex == expectedGroupIndex;
    outputBuffer[linearDispatchIndex] = (idsMatch && groupIndexMatches) ? 1 : 0;
}

// All 64 dispatched threads should validate their dispatch ID,
// group-thread ID, group ID, and group-index relationship.
// CHECK-COUNT-64: 1
