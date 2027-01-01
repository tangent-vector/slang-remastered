// Taking the address of a local interface-typed variable is not supported.
// The existential value has an internal representation (tagged union / AnyValue)
// whose pointer type does not match IFoo*. The address-of operation is rejected
// because the operand's internal type differs from the declared interface type.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv

interface IFoo
{
    func getVal() -> int;
}

struct Alpha : IFoo
{
    var x : int;
    func getVal() -> int { return x + 1; }
}

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var a : Alpha;
    a.x = 9;
    var local : IFoo = a;

    // CHECK: error[E30019]
    var p : IFoo* = &local;
}
