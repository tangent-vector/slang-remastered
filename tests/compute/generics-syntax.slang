//TEST:COMPARE_COMPUTE(targets=all):

// Confirm that generics syntax can be used in user
// code and generates valid output.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct GenStruct<T>
{
	var x : T;
}

func test<T>(val : T) -> T
{
	return val;
}


[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	var inVal : float = float(tid);

	var outVal : float = test<float>(inVal);

	outputBuffer[tid] = outVal;
}