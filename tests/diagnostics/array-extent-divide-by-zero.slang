//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -entry computeMain -profile cs_5_0 -target spirv

// A generic array extent `N / M` is a symbolic `BuiltinOperationIntVal(Div)`. Specializing it
// with `M == 0` must fold through `BuiltinOperationIntVal::tryFoldImpl`'s divide-by-zero guard
// and emit a diagnostic, rather than crashing during constant folding.

param outputBuffer : RWStructuredBuffer<int>;

// CHECK: divide by zero
func f<let N : int, let M : int>() -> int
{
    var a : int[N / M];
    return a.getCount();
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = f<10, 0>();
}
