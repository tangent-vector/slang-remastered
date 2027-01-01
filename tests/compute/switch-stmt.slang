//TEST:COMPARE_COMPUTE(targets=all):

// Test that `swith` statement works

func test(inVal : int) -> int
{
	var result : int = inVal;
	switch(inVal)
	{
	case 0:
		result = 16;
		break;

	case 2:
	case 5:
		result = inVal + 16;
		break;

	case 4:
		{}
		break;

	default:
	case 3:
		result = 0;
		break;
	}

	return result;
}

//TEST_INPUT:ubuffer(data=[0 1 2 3 4 5 6 7], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;
	var inVal : int = outputBuffer[tid];
	var outVal : int = test(inVal);
	outputBuffer[tid] = outVal;
}
