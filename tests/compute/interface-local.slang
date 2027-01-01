// interface-local.slang

// Test basic use of an interface as an existential type
// for a local variable, instead of just as a constraint
// on a generic type parameter.
//
// Because the existential is created and then used inside
// the same function, we can eliminate it via simple
// local optimizations.

// on a generic type parameter.

//TEST:COMPARE_COMPUTE(targets=all):


interface IHelper
{
	func getVal() -> int;
}

struct HelperImpl : IHelper
{
	var storedVal : int;

	func getVal() -> int { return storedVal; }
}

func test(val : int) -> int
{
    var helperImpl : HelperImpl = HelperImpl(val);

    var existentialHelper : IHelper = helperImpl;

    return existentialHelper.getVal();
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;
	var inputVal : int = int(tid);
	var outputVal : int = test(inputVal);
	gOutputBuffer[tid] = outputVal;
}