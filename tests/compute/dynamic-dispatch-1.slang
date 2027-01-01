//TEST:COMPARE_COMPUTE(targets=all):

// Test dynamic dispatch code gen for non-static member functions.

[anyValueSize(16)]
interface IInterface
{
	func Compute(inVal : int) -> int;
}

func GenericCompute<T:IInterface>(obj : T, inVal : int) -> int
{
	return obj.Compute(inVal);
}

struct Impl : IInterface
{
    var base : int;
	func Compute(inVal : int) -> int { return base + inVal * inVal; }
}

func test(inVal : int) -> int
{
    var obj : Impl;
    obj.base = 1;
	return GenericCompute<Impl>(obj, inVal);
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
