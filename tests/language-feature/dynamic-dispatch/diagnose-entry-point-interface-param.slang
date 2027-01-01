// Interface-typed entry point parameters require type conformance information
// to generate dispatch code. Without any registered conformances, the compiler
// cannot determine which concrete types may be passed and must reject the code.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -stage compute -entry computeMain

[anyValueSize(16)]
interface IFoo
{
    func getValue() -> float;
}

struct ImplA : IFoo
{
    var v : float;
    func getValue() -> float { return v; }
}

struct ImplB : IFoo
{
    var v : float;
    func getValue() -> float { return v * 2.0; }
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain(@Uniform foo : IFoo)
{
    // CHECK: error[E50100]
    outputBuffer[0] = foo.getValue();
}
