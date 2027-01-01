//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Test that upcasting an existential from a derived interface to a base
// interface compiles and produces correct results (GitHub #10156).

interface IBase
{
    func getValue() -> float;
}

interface IDerived : IBase
{
    func transform(input : float) -> float;
}

interface IGrandchild : IDerived
{
    func extra() -> float;
}

struct Impl : IDerived
{
    var v : float;
    func getValue() -> float { return v; }
    func transform(input : float) -> float { return input + v; }
}

struct GrandchildImpl : IGrandchild
{
    var v : float;
    func getValue() -> float { return v; }
    func transform(input : float) -> float { return input + v; }
    func extra() -> float { return v * 2.0; }
}

// Generic interface hierarchy.
interface IGenBase<T : IArithmetic>
{
    func getValue() -> T;
}

interface IGenDerived<T : IArithmetic> : IGenBase<T>
{
    func transform(input : T) -> T;
}

struct GenImpl : IGenDerived<float>
{
    var v : float;
    func getValue() -> float { return v; }
    func transform(input : float) -> float { return input + v; }
}

func useBase(base : IBase) -> float
{
    return base.getValue();
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var impl : Impl;
    impl.v = 10.0;
    var derived : IDerived = impl;

    // Interface-to-interface upcast: IDerived -> IBase
    var base : IBase = derived;
    outputBuffer[0] = base.getValue();

    // Also test through a function call taking IBase
    outputBuffer[1] = useBase(derived);

    // Multi-level transitive upcast: IGrandchild -> IBase (skipping IDerived)
    var gcImpl : GrandchildImpl;
    gcImpl.v = 20.0;
    var gc : IGrandchild = gcImpl;
    var transBase : IBase = gc;
    outputBuffer[2] = transBase.getValue();

    // Sequential upcast: IGrandchild -> IDerived -> IBase
    var mid : IDerived = gc;
    var seqBase : IBase = mid;
    outputBuffer[3] = seqBase.getValue();

    // Generic interface upcast: IGenDerived<float> -> IGenBase<float>
    var gImpl : GenImpl;
    gImpl.v = 30.0;
    var gDerived : IGenDerived<float> = gImpl;
    var gBase : IGenBase<float> = gDerived;
    outputBuffer[4] = gBase.getValue();
}

// CHECK: 10.0
// CHECK: 10.0
// CHECK: 20.0
// CHECK: 20.0
// CHECK: 30.0
