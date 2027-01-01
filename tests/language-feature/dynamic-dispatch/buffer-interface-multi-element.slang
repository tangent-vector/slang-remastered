// RWStructuredBuffer<IFoo> with multiple elements where each element
// is a different concrete type. Tests per-element dispatch through a
// loop, verifying that the buffer correctly tracks the concrete type
// of each element independently.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 1 2 3], stride=4):name=typeSelector
param typeSelector : RWStructuredBuffer<uint>;

[anyValueSize(8)]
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
    func getValue() -> float { return v + 100.0; }
}

struct ImplC : IFoo
{
    var v : float;
    func getValue() -> float { return v * 10.0; }
}

//TEST_INPUT: type_conformance ImplA:IFoo = 0
//TEST_INPUT: type_conformance ImplB:IFoo = 1
//TEST_INPUT: type_conformance ImplC:IFoo = 2

// 4 elements, each 24 bytes = 6 uint32s, total 24 uint32s
//TEST_INPUT: set rwBuffer = ubuffer(data=[0 0 0 0 0 0  0 0 0 0 0 0  0 0 0 0 0 0  0 0 0 0 0 0], stride=4)
param rwBuffer : RWStructuredBuffer<IFoo>;

//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

func makeObject(typeId : uint, val : float) -> IFoo
{
    switch (typeId % 3)
    {
    case 0:
        var a : ImplA;
        a.v = val;
        return a;
    case 1:
        var b : ImplB;
        b.v = val;
        return b;
    default:
        var c : ImplC;
        c.v = val;
        return c;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // Populate buffer with alternating types based on typeSelector
    for (var i : int = 0; i < 4; i++)
    {
        rwBuffer[i] = makeObject(typeSelector[i], float(i + 1));
    }

    // Read back and dispatch each element independently
    for (var i : int = 0; i < 4; i++)
    {
        outputBuffer[i] = rwBuffer[i].getValue();
    }

    // typeSelector = [0, 1, 2, 3]
    // Element 0: ImplA(v=1.0) → 1.0
    // Element 1: ImplB(v=2.0) → 2.0 + 100.0 = 102.0
    // Element 2: ImplC(v=3.0) → 3.0 * 10.0 = 30.0
    // Element 3: ImplA(v=4.0) → 4.0 (3 % 3 = 0 → ImplA)

    // CHECK: 1.0
    // CHECK: 102.0
    // CHECK: 30.0
    // CHECK: 4.0
}
