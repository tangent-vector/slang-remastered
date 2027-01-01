//TEST:COMPARE_COMPUTE(targets=all):

// Test dynamic dispatch code gen for general `This` type.
[anyValueSize(8)]
interface IInterface
{
	func Compute(inVal : int, other : This) -> int;
}

func GenericCompute<T:IInterface>(inVal : int, obj : T, other : T) -> int
{
	return obj.Compute(inVal, other);
}

struct Impl : IInterface
{
    var base : int;
	func Compute(inVal : int, other : This) -> int { return other.base + base + inVal; }
}
func test(inVal : int) -> int
{
    var obj1 : Impl; var obj2 : Impl;
    obj1.base = 1;
    obj2.base = 2;
	return GenericCompute<Impl>(inVal, obj1, obj2);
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
