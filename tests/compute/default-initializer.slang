// default-initializer.slang

// Confirm that a type with a default initializer gets
// default-initialized where appropriate.

//TEST:COMPARE_COMPUTE(targets=all):

struct Stuff
{
	var value : int;

	init()
	{
		value = 16;
	}
}

func test(value : int) -> int
{
	var s : Stuff;
	return value * s.value + value;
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