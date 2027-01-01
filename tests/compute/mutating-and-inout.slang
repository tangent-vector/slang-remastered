// mutating-and-inout.slang

// Test that calling a `[mutating]` method on an `inout` function parameter works.

//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct A
{
	var x : int;

	[mutating] func doThings(y : inout int)
	{
		var tmp : int = x;
		x = y;
		y = tmp;
	}
}

func doThings(a : inout A, val : int) -> int
{
	var val : int = val;
	a.doThings(val);
	return val;
}

func test(val : int) -> int
{
	var a : A = A(val);
	var b : int = val ^ 3;

	var c : int = doThings(a, b);

	var result : int = 0;
	result = result*16 + a.x;
	result = result*16 + b;
	result = result*16 + c;

	return result;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int3)
{
	var val : int = tid.x;
	val = test(val);
	outputBuffer[tid.x] = val;
}
