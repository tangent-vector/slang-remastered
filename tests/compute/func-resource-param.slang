// func-resource-param.slang

// Test that a function with a resource parameter that
// requires non-trivial legalization can be compiled
// to work on GLSL-based targets.

//TEST:COMPARE_COMPUTE(targets=all):


//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[0 16 32 48], stride=4):name=inputBuffer
param inputBuffer : RWStructuredBuffer<int>;

func helper(buffer : RWStructuredBuffer<int>, index : int) -> int
{
	return buffer[index];
}

func test(val : int) -> int
{
    return helper(inputBuffer, val) + val;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var inVal : int = int(dispatchThreadID.x);
    var outVal : int = test(inVal);
    outputBuffer[dispatchThreadID.x] = outVal;
}