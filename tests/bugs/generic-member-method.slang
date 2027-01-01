// Test calling a generic member method with partially specified generic arguments.

//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface INothing
{
    func getVal() -> int;
}

struct Nothing : INothing
{
    func getVal() -> int { return 0; }
}

interface IImpl
{
    func computeAdd<TNothing : INothing, TNothing2 : INothing>(nothingArg : TNothing, nothing : TNothing2, otherVal : int) -> int;
}

struct Impl : IImpl
{
    var thisVal : int;
    init()
    {
        thisVal = 1;
    }
    // Introduce two generic parameters so we can construct a partially specialized invoke.
    func computeAdd<TNothing : INothing, TNothing2 : INothing>(nothingArg : TNothing, nothing : TNothing2, otherVal : int) -> int
    {
        return thisVal + otherVal + nothingArg.getVal();
    }
    func doThing(otherVal : int) -> int
    {
        var nothing : Nothing;
        // Partially specialize the invoke.
        // This will result in construction of `PartiallySpecializedInvokeExpr`.
        // We need to make sure the baseExpr is persisted during this step.
        return computeAdd<Nothing>(nothing, nothing, otherVal);
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var impl : Impl;
    var nothing : Nothing;
    outputBuffer[0] = impl.doThing(2);
}
