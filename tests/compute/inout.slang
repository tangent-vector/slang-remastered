//TEST:COMPARE_COMPUTE(targets=all):

// Test that we correctly support both `out`
// and `inout` function parameters.

func testOut(x : int, y : out int)
{
	y = x;
}

func testInOut(x : int, y : inout int)
{
	y = y + x;
}

func testInout(x : int, y : inout int)
{
	y = y + x;
}

func test(inVal : int) -> int
{
	var x0 : int = inVal;
	var x1 : int;

	testOut(x0, x1);

	var x2 : int = x0;
	testInOut(x1, x2);

	var x3 : int = x0;
	testInout(x2, x3);

	return x3;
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