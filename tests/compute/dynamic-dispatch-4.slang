//TEST:COMPARE_COMPUTE(targets=all):

// Test dynamic dispatch code gen for generic-typed local variables.

[anyValueSize(8)]
interface IInterface
{
    [mutating]
    func Compute(inVal : int) -> int;
}

func GenericCompute<T:IInterface>(inVal : int) -> int
{
    var obj : T;
    obj.Compute(3);
    return obj.Compute(inVal); // 3 + inVal
}

struct Impl : IInterface
{
    var base : int;
    [mutating]
    func Compute(inVal : int) -> int
    {
        var result : int = base + inVal;
        base = inVal;
        return result;
    }
}

func test(inVal : int) -> int
{
    return GenericCompute<Impl>(1);
}

//TEST_INPUT:ubuffer(data=[0 1 2 3], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var inVal : int = outputBuffer[tid];
    var outVal : int = test(inVal);
    outputBuffer[tid] = outVal;
}
