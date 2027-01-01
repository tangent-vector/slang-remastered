//TEST:COMPARE_COMPUTE(targets=all):


// Access fields of a `struct` type from within a "method" by
// using an explicit `this` expression.

struct A
{
	var x : float;

	func addWith(y : float) -> float
	{
		return this.x + y;
	}
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;


func test(inVal : float) -> float
{
	var a : A;
	a.x = inVal;
	return a.addWith(inVal*inVal);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;
	var inVal : float = float(tid);
	var outVal : float = test(inVal);
	outputBuffer[tid] = outVal;
}