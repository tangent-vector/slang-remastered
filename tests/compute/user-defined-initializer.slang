// user-defined-initializer.slang

// Confirm that user-defined initializer/constructor
// methods in a type work as expected.

//TEST:COMPARE_COMPUTE(targets=all):

struct Pair
{
	var head : int;
	var tail : int;

	init(h : int, t : int)
	{
		head = h;
		tail = t;
	}

	func getHead() -> int { return head; }
	func getTail() -> int { return tail; }
}

func test(value : int) -> int
{
	var p : Pair = Pair(value, value+1);
	return p.getHead()*16 + p.getTail();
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