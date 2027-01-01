//TEST:COMPARE_COMPUTE(targets=all):

// Test that a global variable (not a shader parameter)
// with an initializer works.

@Strand var gVar : int = 16;

func test(inVal : int) -> int
{
	return inVal + gVar;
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