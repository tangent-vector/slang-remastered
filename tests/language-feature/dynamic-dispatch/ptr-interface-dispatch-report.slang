// Verify that -report-dynamic-dispatch-sites correctly reports dispatch sites
// when multiple implementations conform to the same interface. The report
// should list the generated dispatch code regardless of implementation details.

//TEST:SIMPLE(filecheck=REPORT):-target spirv -stage compute -entry computeMain -report-dynamic-dispatch-sites

param outputBuffer : RWStructuredBuffer<int>;

interface IFoo
{
    func getVal() -> int;
}

struct Impl1 : IFoo
{
    var val : int;
    func getVal() -> int { return val; }
}

struct Impl2 : IFoo
{
    var val : int;
    func getVal() -> int { return val * 2; }
}

func make(id : int) -> IFoo
{
    if (id == 0)
    {
        var a : Impl1;
        a.val = 1;
        return a;
    }
    else
    {
        var b : Impl2;
        b.val = 2;
        return b;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var obj = make(0);
    // REPORT: note[E50102]: generated {{.*}} dispatch code
    outputBuffer[0] = obj.getVal();
}
