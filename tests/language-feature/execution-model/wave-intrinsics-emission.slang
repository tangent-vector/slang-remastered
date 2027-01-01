// Test emission of core wave intrinsics across HLSL and GLSL targets.
// From the docs: "Threads in a wave can synchronize and share data efficiently
// using wave-tangled functions such as ballots, reductions, shuffling..."
//
// Verifies WaveIsFirstLane, WaveGetLaneIndex, WaveGetLaneCount,
// WaveActiveBallot, and WaveReadLaneFirst emit correct target-specific code.

// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3004: undeclared identifier 'WaveIsFirstLane'
//TEST:SIMPLE(filecheck=CHECK_SPIRV): -target spirv-asm -stage compute -entry computeMain

param output : RWStructuredBuffer<uint>;

// CHECK_HLSL: [numthreads(32, 1, 1)]
// CHECK_GLSL: layout(local_size_x = 32
// CHECK_SPIRV: BuiltIn SubgroupLocalInvocationId
// CHECK_SPIRV: BuiltIn SubgroupSize

[shader("compute")]
[numthreads(32, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // WaveIsFirstLane
    // CHECK_HLSL: WaveIsFirstLane
    // CHECK_GLSL: subgroupElect
    // CHECK_SPIRV: OpGroupNonUniformElect
    var isFirst : bool = WaveIsFirstLane();

    // WaveGetLaneIndex
    // CHECK_HLSL: WaveGetLaneIndex
    // CHECK_GLSL: gl_SubgroupInvocationID
    // CHECK_SPIRV: OpLoad {{.*}} %SubgroupLocalInvocationId
    var laneIdx : uint = WaveGetLaneIndex();

    // WaveGetLaneCount
    // CHECK_HLSL: WaveGetLaneCount
    // CHECK_GLSL: gl_SubgroupSize
    // CHECK_SPIRV: OpLoad {{.*}} %SubgroupSize
    var laneCount : uint = WaveGetLaneCount();

    // WaveActiveBallot
    // CHECK_HLSL: WaveActiveBallot
    // CHECK_GLSL: subgroupBallot
    // CHECK_SPIRV: OpGroupNonUniformBallot
    var ballot : uint4 = WaveActiveBallot(tid.x < 16);

    // WaveReadLaneFirst
    // CHECK_HLSL: WaveReadLaneFirst
    // CHECK_GLSL: subgroupBroadcastFirst
    // CHECK_SPIRV: OpGroupNonUniformBroadcastFirst
    var firstValue : uint = WaveReadLaneFirst(tid.x);

    output[tid.x] = uint(isFirst) + laneIdx + laneCount + ballot.x + firstValue;
}
