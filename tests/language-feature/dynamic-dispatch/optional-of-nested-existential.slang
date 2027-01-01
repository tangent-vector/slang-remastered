//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Test an `Optional` of an interface type whose implementation holds another interface-typed
// field. The storage for the outer interface value holds the storage for the inner one, so the
// inner one has to be sized first.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IInner
{
    func get() -> float;
}

struct InnerA : IInner
{
    var a : float;
    func get() -> float { return a; }
}

struct InnerB : IInner
{
    var b : float4;
    func get() -> float { return b.x; }
}

interface IOuter
{
    func eval() -> float;
}

struct OuterA : IOuter
{
    var inner : IInner;
    func eval() -> float { return inner.get(); }
}

struct OuterB : IOuter
{
    var v : float;
    func eval() -> float { return v; }
}

func makeInner(id : int) -> IInner
{
    if (id == 0)
    {
        var a : InnerA;
        a.a = 1.0;
        return a;
    }
    var b : InnerB;
    b.b = float4(2.0);
    return b;
}

func makeOuter(id : int) -> IOuter
{
    if (id < 2)
    {
        var a : OuterA;
        a.inner = makeInner(id);
        return a;
    }
    var b : OuterB;
    b.v = 3.0;
    return b;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    for (var id : int = 0; id < 4; id++)
    {
        var outer : Optional<IOuter> = none;
        if (id < 3)
            outer = makeOuter(id);

        var result : float = -1.0;
        if (let value = outer)
            result = value.eval();
        outputBuffer[id] = result;
    }

    // CHECK: 1.0
    // CHECK-NEXT: 2.0
    // CHECK-NEXT: 3.0
    // CHECK-NEXT: -1.0
}
