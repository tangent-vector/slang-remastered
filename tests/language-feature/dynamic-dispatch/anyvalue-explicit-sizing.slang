// Explicit [anyValueSize] with two scenarios:
// 1. Exact fit: [anyValueSize(8)] where the largest impl is exactly 8 bytes.
// 2. Oversized: [anyValueSize(32)] where the largest impl is only 8 bytes.
// Both should dispatch correctly without errors.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
//TEST:SIMPLE(filecheck=SIZE):-target spirv-asm -stage compute -entry computeMain -dump-ir-after inferAnyValueSizeWhereNecessary

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[anyValueSize(8)]
interface IExact
{
    func getValue() -> int;
}

struct ExactSmall : IExact
{
    var v : int;
    func getValue() -> int { return v; }
}

struct ExactFull : IExact
{
    var a : int;
    var b : int;
    func getValue() -> int { return a + b; }
}

[anyValueSize(32)]
interface IOversized
{
    func getValue() -> int;
}

struct OversizedSmall : IOversized
{
    var v : int;
    func getValue() -> int { return v; }
}

struct OversizedFull : IOversized
{
    var a : int;
    var b : int;
    func getValue() -> int { return a + b; }
}

func makeExact(id : int) -> IExact
{
    if (id == 0)
    {
        var s : ExactSmall;
        s.v = 10;
        return s;
    }
    else
    {
        var f : ExactFull;
        f.a = 20;
        f.b = 30;
        return f;
    }
}

func makeOversized(id : int) -> IOversized
{
    if (id == 0)
    {
        var s : OversizedSmall;
        s.v = 100;
        return s;
    }
    else
    {
        var f : OversizedFull;
        f.a = 200;
        f.b = 300;
        return f;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // Exact-fit interface: small impl returns 10
    var a = makeExact(0);
    outputBuffer[0] = a.getValue();
    // CHECK: 10

    // Exact-fit interface: full impl returns 20 + 30 = 50
    var b = makeExact(1);
    outputBuffer[1] = b.getValue();
    // CHECK: 50

    // Oversized interface: small impl returns 100
    var c = makeOversized(0);
    outputBuffer[2] = c.getValue();
    // CHECK: 100

    // Oversized interface: full impl returns 200 + 300 = 500
    var d = makeOversized(1);
    outputBuffer[3] = d.getValue();
    // CHECK: 500
}
// Verify explicit AnyValueSize attributes are preserved in the IR.
// SIZE: AnyValueSize(8 : Int)
// SIZE: %IExact
// SIZE: AnyValueSize(32 : Int)
// SIZE: %IOversized
