//TEST:COMPARE_COMPUTE(targets=all):


struct S
{
	var a : int4;
	var b : int4;
}

//TEST_INPUT:ubuffer(data=[1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30 31 32], stride=32):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<S>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	outputBuffer[tid].b.y = outputBuffer[0].a.x;
}