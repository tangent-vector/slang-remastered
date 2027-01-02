//TEST:SIMPLE(filecheck=CHECK): -stage compute -entry computeMain -target spirv -O0 -g3
param outputBuffer : RWStructuredBuffer<int>;

// Regression test for shader-slang/slang#11616: two sibling [ForceInline] calls in one caller.
//
// Each sibling call must have a top-level inline site. The caller-scope restore
// after the first call assigns an empty inline chain, so the second call cannot
// inherit the first call's site.

[ForceInline]
func firstInline(a : int, b : int) -> int
{
    return a * 2 + b;
}

[ForceInline]
func secondInline(a : int, b : int) -> int
{
    return a + b * 3;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var i : int = int(dispatchThreadID.x);
    var r0 : int = firstInline(16, 10);
    var r1 : int = secondInline(7, 5);
    outputBuffer[i] = r0 + r1;
}

// Two top-level DebugInlinedAt records (Line + Scope only), one per inlined call.
// CHECK-COUNT-2: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugInlinedAt %uint_{{[0-9]+}} %{{[0-9]+}}{{$}}
// No call is nested under the other: no three-operand (Line + Scope + Inlined) DebugInlinedAt.
// CHECK-NOT: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugInlinedAt %uint_{{[0-9]+}} %{{[0-9]+}} %{{[0-9]+}}
// CHECK-NOT: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugNoScope
