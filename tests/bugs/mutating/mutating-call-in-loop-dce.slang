//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

// Confirm that a SideEffectFree mutable method does not get DCE'd when
// it is called from within a loop.

struct C
{
    var a : int;
    [mutating]
    func add() -> int
    {
        a++;
        return a;
    }
    [mutating]
    func init()
    {
        a = 0;
    }
}
func doSomething(d_in : C) -> int
{
    var d : C = d_in;
    var rs : int = 0;
    for (var i : int = 0; i < 10; i++)
        rs = d.add();
    return rs;
}

//TEST_INPUT:ubuffer(data=[0], stride=4):out, name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var c : C;
    c.init();
    outputBuffer[tid] = doSomething(c);
}
