//TEST:COMPARE_COMPUTE(targets=all):

struct Test
{
	var a : float4;
	var b : uint;
	var c : float;
}


func test(val : uint) -> uint
{
	var t : Test = Test(float4(1.0f), 16, 99.0f);
	return val + t.b;
}

//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	var inVal : uint = tid;
	var outVal : uint = test(inVal);

	outputBuffer[tid] = outVal;
}