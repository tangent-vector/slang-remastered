//TEST:COMPARE_COMPUTE(targets=all):

// Test IR code generation for the `?:` "select" operator

func test(input : int) -> int
{
	return input > 1 ? -input : input;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[dispatchThreadID.x] = test(int(dispatchThreadID.x));
}