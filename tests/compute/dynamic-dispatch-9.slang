//TEST:COMPARE_COMPUTE(targets=all):

// Test dynamic dispatch code gen for initializing an extential value
// from a generic value.

[anyValueSize(16)]
interface IInterface
{
	func Compute(inVal : int) -> int;
}

func GenericCompute0(obj : IInterface, inVal : int) -> int
{
    return obj.Compute(inVal);
}

func GenericCompute1<T:IInterface>(obj : T, inVal : int) -> int
{
    var iobj : IInterface = obj;
	return iobj.Compute(inVal) +
        GenericCompute0(obj, inVal) -
        GenericCompute0(iobj, inVal);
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
	return GenericCompute1(obj, inVal);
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
