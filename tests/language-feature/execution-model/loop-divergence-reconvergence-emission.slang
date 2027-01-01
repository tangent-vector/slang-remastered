// Test wave operations with loop divergence and reconvergence.
// From the docs: "Divergence occurs when some threads exit a loop while the rest
// continue. Reconvergence occurs when all threads have exited the loop."
//
// Verifies that wave ops emit correctly after a loop where threads iterate
// different numbers of times (causing divergence), then reconverge.

// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3004: undeclared identifier 'WaveActiveSum'
//TEST:SIMPLE(filecheck=CHECK_SPIRV): -target spirv-asm -stage compute -entry computeMain

param output : RWStructuredBuffer<int>;

// CHECK_HLSL: [numthreads(128, 1, 1)]
// CHECK_GLSL: layout(local_size_x = 128

[shader("compute")]
[numthreads(128, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var idx : int = int(tid.x);

    // Each thread iterates a different number of times based on its index.
    // This causes divergence within the loop.
    var numLoops : int = 10 + (idx & 3);  // 10, 11, 12, or 13 iterations
    var acc : int = 0;
    for (var i : int = 0; i < numLoops; ++i)
    {
        acc += i;
    }

    // After the loop, all threads have reconverged.
    // Wave operation should include all threads in the wave.
    // CHECK_HLSL: WaveActiveSum
    // CHECK_GLSL: subgroupAdd
    // CHECK_SPIRV: OpGroupNonUniformIAdd
    var waveTotal : int = WaveActiveSum(acc);

    // CHECK_HLSL: WaveActiveMax
    // CHECK_GLSL: subgroupMax
    // CHECK_SPIRV: OpGroupNonUniformSMax
    var waveMax : int = WaveActiveMax(acc);

    output[idx] = waveTotal + waveMax;
}
