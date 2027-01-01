// gh-775-ext.slang
//TEST:COMPARE_COMPUTE(targets=all):

func test(inVal : int) -> int
{
    static @Strand var kVal : int = 16;
    return inVal + kVal;
}

//TEST_INPUT:ubuffer(data=[9 9 9 9], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	var inVal : int = int(tid);
	var outVal : int = test(inVal);

	outputBuffer[tid] = outVal;
}