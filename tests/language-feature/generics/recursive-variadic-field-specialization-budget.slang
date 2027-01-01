//TEST:SIMPLE(diag=CHECK): -target spirv

// Verify an infinitely growing recursive field type fails cleanly during
// lowering instead of recursing indefinitely through ctor/layout paths.

struct LoopField<each T>
{
    var next : LoopField<T, int>;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var value : LoopField<int> = LoopField<int>();
}
//CHECK: maximum type nesting level exceeded
