// Implicit pointer conversions between incompatible types are rejected.
// All four directions are tested per reviewer feedback:
// 1. Ptr<struct> -> Ptr<interface>  (memory layout mismatch)
// 2. Ptr<interface> -> Ptr<struct>  (memory layout mismatch)
// 3. Ptr<struct> -> Ptr<struct>    (no struct inheritance in Slang)
// 4. Ptr<interface supertype> -> Ptr<interface subtype> (narrowing)

//TEST:SIMPLE(diag=CHECK,non-exhaustive): -target spirv

interface IBase
{
    func getVal() -> int;
}

interface IDerived : IBase
{
    func getExtra() -> int;
}

struct Foo : IDerived
{
    var val : int;
    func getVal() -> int { return val; }
    func getExtra() -> int { return val + 1; }
}

struct Bar
{
    var val : int;
}

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var f : Foo;
    f.val = 5;
    var pf : Foo* = &f;

    // 1. Ptr<struct> -> Ptr<interface>: rejected (layout mismatch)
    // CHECK: error[E30019]
    // CHECK: not bit equivalent
    var ip : IBase* = pf;

    // 2. Ptr<interface> -> Ptr<struct>: rejected
    // CHECK: error[E30019]
    // CHECK-NOT: not bit equivalent
    var pf2 : Foo* = ip;

    // 3. Ptr<struct> -> Ptr<another struct>: rejected (no struct inheritance)
    var b : Bar;
    // CHECK: error[E30019]
    // CHECK-NOT: not bit equivalent
    var pf3 : Foo* = &b;

    // 4. Ptr<interface supertype> -> Ptr<interface subtype>: rejected (narrowing)
    var ib : IBase;
    var ibp : IBase* = &ib;
    // CHECK: error[E30019]
    // CHECK-NOT: not bit equivalent
    var dp : IDerived* = ibp;

    outputBuffer[0] = 0;
}
