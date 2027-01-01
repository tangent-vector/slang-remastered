// ssa-reduce-bug.slang
//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 3 1 2 6 4 7 6], stride=4):name=inputBuffer
param inputBuffer : RWStructuredBuffer<int>;
//TEST_INPUT:ubuffer(data=[8 8 8 8 8 8 8 8], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func reduce(val : int2) -> int2
{
	var val : int2 = val;
	for(var ii : int = 0; ii < 4; ++ii)
	{
		if(inputBuffer[ii] != 8)
		{
			val.x = max(val.x, inputBuffer[ii]);
			val.y = min(val.y, inputBuffer[ii + 4]);
		}
	}
	return val;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	var inVal : int2 = int2(inputBuffer[tid], inputBuffer[tid + 4]);

	var outVal : int2 = reduce(inVal);

	outputBuffer[tid] = outVal.x;
	outputBuffer[tid + 4] = outVal.y;
}