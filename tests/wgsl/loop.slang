//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry computeMain -stage compute

// Verify that structured loops use WGSL's native `loop` statement while preserving conditional
// exits, explicit breaks, and continues.

[vk.binding(0, 0)]
param limits : StructuredBuffer<uint>;

[vk.binding(1, 0)]
param results : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var i : uint = 0;
    var sum : uint = 0;
    for (;; i++)
    {
        if (i >= limits[tid.x])
            break;
        if ((i & 1) == 0)
            continue;
        if (i == 7)
            break;
        sum += i;
    }
    results[tid.x] = sum + i;
}

// WGSL: var [[I:i_[0-9]+]] : u32 = u32(0);
// WGSL: loop
// WGSL: break;
// WGSL: [[I]] = [[I]] + u32(1);
// WGSL-NEXT: continue;
// WGSL: break;
// WGSL: [[I]] = [[I]] + u32(1);

// SPIRV: OpEntryPoint GLCompute
// SPIRV: OpLoopMerge
