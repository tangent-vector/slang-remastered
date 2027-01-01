// Global shader parameters of interface type require type conformance
// information to generate dispatch code. Without registered conformances,
// the compiler cannot determine which concrete types may be stored in
// the parameter and must reject the code with error 50100.
//
// The ConstantBuffer<IFoo> wrapper is the supported way to declare
// interface-typed globals for dynamic dispatch (bare `uniform IFoo`
// at global scope crashes; see diagnose-global-interface-param-bare.slang).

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

param gFoo : ConstantBuffer<IFoo>;

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // CHECK: error[E50100]
    // CHECK: IFoo
    outputBuffer[0] = gFoo.getValue();
}
