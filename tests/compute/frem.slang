// frem.slang

//TEST:COMPARE_COMPUTE(targets=all): -output-using-type
//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type

// Test uses of floating-point `%` operator.

param gInput : RWStructuredBuffer<float>;
//TEST_INPUT:ubuffer(data=[2.0 1.0 5.0 2.0 1.0 -4.0 -5.0 4.0], stride=4):name=gInput

func test(inVal : int) -> int
{
    var a : float = gInput[inVal*2];
    var b : float = gInput[inVal*2 + 1];
    return int(a % b);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[Shader("compute")]
[NumThreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
	var tid : int = dispatchThreadID.x;
	var inVal : int = tid;
	var outVal : int = test(inVal);
	outputBuffer[tid] = float(outVal);
}
