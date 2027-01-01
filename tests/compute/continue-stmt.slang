//TEST:COMPARE_COMPUTE(targets=all):

// Test that `break` from a loop works.

func test(inVal : int) -> int
{
	var ii : int = 0;
	do
	{
		if(ii < inVal)
		{
		    ii++;
			continue;
		}
		break;
	}
	while(true);

	return -ii;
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