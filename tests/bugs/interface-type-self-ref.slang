//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IFoo
{
    func compute(param : out IFoo) -> int;
}

struct Impl : IFoo
{
    func compute(param : out IFoo) -> int
    {
        param = this;
        return 0;
    }
}

func f(p : IFoo) -> int
{
    var r : IFoo;
    return p.compute(r);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var index : int = dispatchThreadID.x;
    var impl : Impl;
    outputBuffer[index] = f(impl);
}
