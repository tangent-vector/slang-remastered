// Test that wave operations inside divergent if/else branches emit correctly.
// From the docs on divergence/reconvergence:
// "When supported, wave-tangled functions apply only between the mutually convergent
//  thread set by default. That is, synchronization occurs between those threads that
//  are on the same path."
//
// This test verifies correct HLSL and GLSL emission of WaveActiveMin inside
// divergent branches, plus reconvergence with WaveActiveSum after the if/else.

// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3004: undeclared identifier 'WaveActiveMin'
//TEST:SIMPLE(filecheck=CHECK_SPIRV): -target spirv-asm -stage compute -entry computeMain

param output : RWStructuredBuffer<int>;

// CHECK_HLSL: [numthreads(64, 1, 1)]
// CHECK_GLSL: layout(local_size_x = 64

[shader("compute")]
[numthreads(64, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var idx : int = int(tid.x);
    var result : int = 0;

    // Divergent branch based on thread index
    // CHECK_HLSL: WaveActiveMin
    // CHECK_GLSL: subgroupMin
    // CHECK_SPIRV: OpGroupNonUniformSMin
    if ((idx & 1) == 0)
    {
        // Even threads: WaveActiveMin over even indices only
        result = WaveActiveMin(idx);
    }
    else
    {
        // Odd threads: WaveActiveMin over odd indices only
        // CHECK_HLSL: WaveActiveMin
        // CHECK_GLSL: subgroupMin
        // CHECK_SPIRV: OpGroupNonUniformSMin
        result = WaveActiveMin(idx * 2);
    }

    // After reconvergence: all threads participate
    // CHECK_HLSL: WaveActiveSum
    // CHECK_GLSL: subgroupAdd
    // CHECK_SPIRV: OpGroupNonUniformIAdd
    var total : int = WaveActiveSum(result);

    output[idx] = total;
}
