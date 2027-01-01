// assoctype-nested.slang

// Confirm that an associated type can be declared nested in its parent.

//TEST:COMPARE_COMPUTE(targets=all):

interface IRandomGenerator
{
	[mutating] func generateVal() -> int;
}

interface IRandomStrategy
{
	associatedtype Generator : IRandomGenerator;
	func makeGenerator(seed : int) -> Generator;
}

func helper<T:IRandomStrategy>(strategy : T, seed : int) -> int
{
	var generator = strategy.makeGenerator(seed);
	let val = generator.generateVal();
	return val;
}

struct CounterStrategy : IRandomStrategy
{
	struct Generator : IRandomGenerator
	{
		var state : int;
		[mutating] func generateVal() -> int
		{
			return state++;
		}
	}

	func makeGenerator(seed : int) -> Generator
	{
		var generator : Generator = Generator(seed);
		return generator;
	}
}

func test(val : int) -> int
{
	var strategy : CounterStrategy;
	return helper(strategy, val);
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
