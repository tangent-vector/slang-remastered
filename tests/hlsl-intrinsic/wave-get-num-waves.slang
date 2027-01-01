// Test WaveGetNumWaves - returns the number of waves (subgroups) in current workgroup
// Equivalent to GLSL gl_NumSubgroups

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):
// Disabled on WebGPU until slang-test's Dawn is updated: WGSL maps WaveGetNumWaves to the
// num_subgroups built-in (subgroup_id language extension), which the pinned Dawn does not know
// yet (see #13861). tests/wgsl/wave-get-num-waves.slang checks the emitted WGSL.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[numthreads(4, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : uint = dispatchThreadID.x;

    // Get the number of waves in the workgroup
    var numWaves : uint = WaveGetNumWaves();

    // Get the wave size for reference
    var waveSize : uint = WaveGetLaneCount();

    // With 4 threads in the workgroup:
    // - If wave size >= 4: numWaves should be 1
    // - If wave size == 2: numWaves should be 2
    // - If wave size == 1: numWaves should be 4
    // The formula is: numWaves = ceil(totalThreads / waveSize)

    // We can't predict the exact value since it depends on hardware,
    // but we can verify that numWaves > 0 and is consistent with the wave size
    var validNumWaves : bool = (numWaves > 0);

    // Verify consistency: numWaves * waveSize >= 4 (total threads)
    // and (numWaves - 1) * waveSize < 4
    var consistent : bool = (numWaves * waveSize >= 4u);
    if (numWaves > 1)
    {
        consistent = consistent && ((numWaves - 1u) * waveSize < 4u);
    }

    // Output:
    // - Bits 0-7: numWaves (for debugging)
    // - Bit 8: validNumWaves
    // - Bit 9: consistent
    var result : uint = (numWaves & 0xFFu) | (validNumWaves ? 0x100u : 0u) | (consistent ? 0x200u : 0u);
    outputBuffer[idx] = result;

    // All lanes should have bits 8 and 9 set (0x300 = 768 minimum, plus numWaves in lower bits)
    // We just check that the result is non-zero and has the validation bits set
    // CHECK-COUNT-4: {{[0-9A-Fa-f]*[3-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f]}}
}

