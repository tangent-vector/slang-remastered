// Verify that an explicit [anyValueSize(7)] produces an error when a
// conforming type requires 8 bytes of storage. LargeImpl has two int
// fields (8 bytes total), which exceeds the 7-byte limit by exactly 1
// byte — boundary value testing for off-by-one in the size check.

//TEST:SIMPLE(diag=CHECK):-target spirv

[anyValueSize(7)]
interface IFoo
{
    func getValue() -> int;
}

struct SmallImpl : IFoo
{
    var v : int;
    func getValue() -> int { return v; }
}

struct LargeImpl : IFoo
/*CHECK:
       ^^^^^^^^^ type does not fit in size required by interface
       ^^^^^^^^^ type 'LargeImpl' does not fit in the size required by its conforming interface.
       ^^^^^^^^^ sizeof(LargeImpl) is 8, limit is 7
*/
{
    var a : int;
    var b : int;
    func getValue() -> int { return a + b; }
}

param outputBuffer : RWStructuredBuffer<int>;

func makeFoo(id : int) -> IFoo
{
    if (id == 0)
    {
        var s : SmallImpl;
        s.v = 1;
        return s;
    }
    else
    {
        var l : LargeImpl;
        l.a = 2;
        l.b = 3;
        return l;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var f = makeFoo(0);
    outputBuffer[0] = f.getValue();
}
