//TEST:COMPARE_COMPUTE(targets=all):

// Check that user code can declare and use a generic
// `struct` type.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface ITest
{
	func doThing(x : int) -> int;
}

struct Impl1 : ITest
{
	func doThing(x : int) -> int
	{
		return x * 2;
	}
}

struct Impl2 : ITest
{
    func doThing(x : int) -> int
    {
        return x * 3;
    }
}

struct GenStruct<T : ITest = Impl1>
{
	var obj : T = T();
}

func test(gs : GenStruct, val : int) -> int
{
	return gs.obj.doThing(val);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : int = int(dispatchThreadID.x);

	var outVal : int = 0;

	var gs : GenStruct<Impl1>;
	outVal += test(gs, tid);

	outputBuffer[tid] = outVal;
}
