// interface-extension.slang

// Test that an `extension` applied to an interface type works as users expect

//TEST:COMPARE_COMPUTE(targets=all):

interface ICounter
{
	[mutating] func add(value : int);
}

struct MyCounter : ICounter
{
	var _state : int = 0;

	[mutating] func add(value : int) { _state += value; }
}

extension<T : ICounter> T
{
	[mutating] func increment()
	{
	    this.add(1);
	}
}

func helper<T : ICounter>(counter : inout T)
{
	counter.increment();
}

func test(value : int) -> int
{
	var counter : MyCounter = MyCounter(value);
	counter.increment();
	helper(counter);
	return counter._state;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inVal : int = tid;
    var outVal : int = test(inVal);
    outputBuffer[tid] = outVal;
}
