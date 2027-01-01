//TEST:COMPARE_COMPUTE(targets=all):

// Testing that we can implicitly specialize a generic
// that has a constrained type parameter.


interface ISimple
{
	func getVal() -> int;
}

struct Simple : ISimple
{
	var val : int;

	func getVal() -> int { return val; }
}

func doIt<T : ISimple>(obj : T) -> int
{
	return obj.getVal();
}

func test(val : int) -> int
{
	var simple : Simple;
	simple.val = val;
	return doIt(simple);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : int = int(dispatchThreadID.x);
	var outVal : int = test(tid);
	outputBuffer[tid] = outVal;
}