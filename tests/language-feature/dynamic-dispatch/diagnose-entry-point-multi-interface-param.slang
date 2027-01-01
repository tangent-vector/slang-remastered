// Multiple interface-typed entry point parameters without conformances should
// produce E50100 diagnostics. For most targets, the error surfaces through
// collectEntryPointUniformParams and the normal typeflow path. For CUDA compute,
// which skips that pass, the typeflow pass's diagnoseEntryPointInterfaceParamIfNeeded
// catches the missing conformances directly.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -stage compute -entry computeMain

[anyValueSize(16)]
interface IFoo
{
    func getValue() -> float;
}

[anyValueSize(16)]
interface IBar
{
    func weight() -> float;
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain(@Uniform foo : IFoo, @Uniform bar : IBar)
{
    // CHECK-COUNT-2: error[E50100]
    outputBuffer[0] = foo.getValue() + bar.weight();
}
