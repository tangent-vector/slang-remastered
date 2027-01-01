//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IBase
{
    func get() -> float;
}

struct BaseImpl : IBase
{
    func get() -> float { return 1.0; }
}

struct S
{
    func eval<T:IBase>(obj : T) -> float
    {
        return obj.get();
    }
}

func test<T : IBase>(obj : T) -> float
{
    var s : S;
    return s.eval<T>(obj);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var base : BaseImpl;
	var outVal : float = test<BaseImpl>(base);
	outputBuffer[dispatchThreadID.x] = outVal;
}