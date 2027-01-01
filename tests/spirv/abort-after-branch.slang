//TEST:SIMPLE(filecheck=CHECK): -target spirv -capability abort

// OpAbortKHR is a block terminator. When abort() is called on one arm of a
// branch, the SPIRV legalization pass must strip the abort block's original
// IR branch (replacing it with `unreachable`). This branch-specific test pins
// that the abort block ends at OpAbortKHR, immediately followed by the next
// block's label; abort-after-switch.slang pins the phi-predecessor case.

param outBuf : RWStructuredBuffer<float>;

func pickValue(x : uint) -> float
{
    var v : float;
    if (x > 100)
    {
        abort("oops: %u", x);
        v = 0.0;
    }
    else
    {
        v = 1.0;
    }
    return v;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    outBuf[0] = pickValue(tid.x);
}

// CHECK: OpAbortKHR
// CHECK-NEXT: %{{[a-zA-Z0-9_]+}} = OpLabel
