//TEST:COMPARE_COMPUTE(targets=all):

// Use interface constraints on a generic parameter

interface Helper
{
	func getHelp() -> float;
}

struct A : Helper
{
	var a : float;

	func getHelp() -> float
	{
		// TODO: we should be able to reference a member variable here,
		// but the front-end isn't handling references through `this`
		// properly yet.
		return a;
	}
}

func testHelp<T : Helper>(helper : T) -> float
{
	return helper.getHelp();
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;


[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;
	var inVal : float = float(tid);

	var a : A;
	a.a = inVal;
	var outVal : float = testHelp<A>(a);

	outputBuffer[tid] = outVal;
}