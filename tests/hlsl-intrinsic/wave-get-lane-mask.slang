// Test WaveGetLaneEqMask, WaveGetLaneGeMask, WaveGetLaneGtMask, WaveGetLaneLeMask, WaveGetLaneLtMask
// These are equivalent to GLSL gl_SubgroupEqMask, gl_SubgroupGeMask, etc.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[numthreads(8, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : uint = dispatchThreadID.x;
    var laneIndex : uint = WaveGetLaneIndex();

    // Get all the lane masks
    var eqMask : uint4 = WaveGetLaneEqMask();
    var geMask : uint4 = WaveGetLaneGeMask();
    var gtMask : uint4 = WaveGetLaneGtMask();
    var leMask : uint4 = WaveGetLaneLeMask();
    var ltMask : uint4 = WaveGetLaneLtMask();

    // For simplicity, we'll only check the first component of the masks
    // since our workgroup size is 8, all masks fit in the first uint

    // Expected values for lane with index laneIndex:
    // EqMask: only bit 'laneIndex' is set: 1 << laneIndex
    var expectedEq : uint = 1u << laneIndex;

    // GeMask: bits laneIndex and above are set: ~0 << laneIndex
    var expectedGe : uint = ~0u << laneIndex;

    // GtMask: bits above laneIndex are set: ~0 << (laneIndex + 1), or 0 if laneIndex >= 31
    var expectedGt : uint = (laneIndex >= 31u) ? 0u : (~0u << (laneIndex + 1u));

    // LeMask: bits laneIndex and below are set: (1 << (laneIndex + 1)) - 1, or ~0 if laneIndex >= 31
    var expectedLe : uint = (laneIndex >= 31u) ? ~0u : ((1u << (laneIndex + 1u)) - 1u);

    // LtMask: bits below laneIndex are set: (1 << laneIndex) - 1
    var expectedLt : uint = (1u << laneIndex) - 1u;

    // Verify each mask
    var eqOk : bool = (eqMask.x == expectedEq);
    var geOk : bool = (geMask.x == expectedGe);
    var gtOk : bool = (gtMask.x == expectedGt);
    var leOk : bool = (leMask.x == expectedLe);
    var ltOk : bool = (ltMask.x == expectedLt);

    // Check that components y, z, w are 0 for our small workgroup
    var otherComponentsOk : bool = (eqMask.y == 0u) && (eqMask.z == 0u) && (eqMask.w == 0u);

    // Combine results
    var result : uint = 0u;
    result |= eqOk ? 1u : 0u;
    result |= geOk ? 2u : 0u;
    result |= gtOk ? 4u : 0u;
    result |= leOk ? 8u : 0u;
    result |= ltOk ? 0x10u : 0u;
    result |= otherComponentsOk ? 0x20u : 0u;

    outputBuffer[idx] = result;

    // All lanes should have all bits set (0x3F = 63)
    // CHECK-COUNT-8: 3F
}

