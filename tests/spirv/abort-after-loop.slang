//TEST:SIMPLE(filecheck=CHECK): -target spirv -capability abort

// OpAbortKHR is a block terminator. When abort() is called from a loop body,
// SPIRV legalization must strip the abort block's original branch so the loop
// header and merge phis do not retain a predecessor that never branches.

param outBuf : RWStructuredBuffer<float>;

func loopValue(x : uint) -> float
{
    var v : float = 0.0;
    for (var i : uint = 0; i < 4; i++)
    {
        v += 1.0;
        if (i == x)
        {
            abort("loop: %u", i);
            v = 10.0;
        }
    }
    return v;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    outBuf[0] = loopValue(tid.x);
}

// CHECK: OpLoopMerge
// CHECK: OpAbortKHR
// CHECK-NEXT: %{{[a-zA-Z0-9_]+}} = OpLabel
