// interface-param.slang

// Test basic use of an interface as an existential type
// for a value parameter, instead of just as a constraint
// on a generic type parameter.

//TEST:COMPARE_COMPUTE(targets=all):

interface IHelper
{
	func getVal() -> int;
}

func doTheThing(helper : IHelper) -> int
{
	return helper.getVal();
}

struct HelperImpl : IHelper
{
	var storedVal : int;

	func getVal() -> int { return storedVal; }
}

func test(val : int) -> int
{
    var helperImpl : HelperImpl = HelperImpl(val);
    return doTheThing(helperImpl);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
	var tid : int = dispatchThreadID.x;
	var inputVal : int = tid;
	var outputVal : int = test(inputVal);
	gOutputBuffer[tid] = outputVal;
}
