// Test that passing a struct with an interface-typed field by value to a
// function compiles successfully for the CPU/C++ target.
// See: https://github.com/shader-slang/slang/issues/10394

//TEST:SIMPLE(filecheck=CHECK): -target spirv -stage compute -entry computeMain -conformance "ImplA:IFoo=0"

[anyValueSize(8)]
interface IFoo
{
    func getValue() -> int;
}

struct ImplA : IFoo
{
    var v : int;
    func getValue() -> int { return v; }
}

struct Params
{
    var foo : IFoo;
    var scale : int;
}

func dispatch(p : Params) -> int
{
    return p.foo.getValue() * p.scale;
}

param gParams : ConstantBuffer<Params>;
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = dispatch(gParams);
}

// CHECK: getValue
// CHECK: computeMain
