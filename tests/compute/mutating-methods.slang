// mutating-methods.slang
//TEST:COMPARE_COMPUTE(targets=all):

interface IAccumulator
{
	[mutating] func accumulate(v : int);
}

struct Accumulator : IAccumulator
{
    var state : int;

	[mutating] func accumulate(v : int)
	{
		state += v;
	}

	[mutating] func accumulateMore(v : int)
	{
		this.state += v;
	}
}

func doStuff<A : IAccumulator>(a : inout A)
{
    a.accumulate(16);
}

func test(x : int) -> int
{
    var a : Accumulator;
    a.state = 0;

    a.accumulate(x);
    a.accumulateMore(x);
    doStuff(a);

    return a.state;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
	var tid : int = dispatchThreadID.x;
	outputBuffer[tid] = test(tid);
}
