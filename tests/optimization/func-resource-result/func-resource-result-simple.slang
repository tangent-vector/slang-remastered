// func-resource-result-simple.slang

//TEST:COMPARE_COMPUTE(targets=all):

// Test that a function that returns a resource type can be
// compiled for targets that don't natively support resource
// return values.

//TEST_INPUT:ubuffer(data=[0x11 0x22 0x33 0x44], stride=4):name=inputBuffer
param inputBuffer : RWStructuredBuffer<int>;

func getInputBuffer() -> RWStructuredBuffer<int> { return inputBuffer; }

func test(val : int) -> int
{
	return getInputBuffer()[val];
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inVal : int = tid;
    var outVal : int = test(inVal);
    outputBuffer[tid] = outVal;
}
