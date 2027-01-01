//TEST:COMPARE_COMPUTE(targets=all):

// Test dynamic dispatch code gen for generic-typed return values.
[anyValueSize(8)]
interface IInterface
{
    [mutating]
    func SetVal(inVal : int);
    func Compute() -> int;
}

func CreateT_Inner<T:IInterface>(inVal : int) -> T
{
    var obj : T;
    obj.SetVal(inVal);
    return obj;
}

func CreateT<T:IInterface>(inVal : int) -> T
{
    return CreateT_Inner<T>(inVal);
}

struct Impl : IInterface
{
    var base : int;
    [mutating]
    func SetVal(inVal : int)
    {
        base = inVal;
    }
    func Compute() -> int
    {
        return base;
    }
}

func test() -> int
{
    var obj = CreateT<Impl>(3);
    var obj2 = CreateT_Inner<Impl>(1);
    return obj.Compute() + obj2.Compute();
}

//TEST_INPUT:ubuffer(data=[0 1 2 3], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var outVal : int = test();
    outputBuffer[tid] = outVal;
}
