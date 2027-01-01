// this-type.slang

// Confirm that that `This` type works as expected

//TEST:COMPARE_COMPUTE(targets=all):

interface IFrobable
{
	func frob() -> This;
	func getValue() -> int;
}

struct Thing : IFrobable
{
	var value : int;

	func frob() -> Thing
	{
		var result : Thing = Thing(value * 16);
		return result;
	}

	func getValue() -> int { return value; }
}

func frobnicate<F:IFrobable>(f : F) -> int
{
	return f.frob().getValue();
}

func test(value : int) -> int
{
	var t : Thing = Thing(value);
	return frobnicate(t) + value;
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