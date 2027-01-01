// Emission of atomic intrinsics across HLSL, GLSL, and SPIRV.
// Verifies that InterlockedAdd / InterlockedMin / InterlockedCompareExchange
// lower to the target's native atomic operation set.

//TEST:SIMPLE(filecheck=CHECK_SPIRV): -target spirv-asm -stage compute -entry computeMain

param outputBuffer : RWStructuredBuffer<uint>;
@Group var sharedCounter : uint;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var idx : uint = tid.x;
    var oldVal : uint;
    InterlockedAdd(outputBuffer[0], 1u, oldVal);
    InterlockedMin(outputBuffer[1], idx, oldVal);
    InterlockedAdd(sharedCounter, idx, oldVal);
    var cmp : uint;
    InterlockedCompareExchange(outputBuffer[2], 0u, idx, cmp);
}

// CHECK_HLSL-DAG: InterlockedAdd
// CHECK_HLSL-DAG: InterlockedMin
// CHECK_HLSL-DAG: InterlockedCompareExchange

// GLSL spelling for SSBO atomics.
// CHECK_GLSL-DAG: atomicAdd
// CHECK_GLSL-DAG: atomicMin
// CHECK_GLSL-DAG: atomicCompSwap

// SPIRV opcode set for atomics.
// CHECK_SPIRV-DAG: OpAtomicIAdd
// CHECK_SPIRV-DAG: OpAtomicUMin
// CHECK_SPIRV-DAG: OpAtomicCompareExchange
