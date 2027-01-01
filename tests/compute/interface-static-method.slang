// interface-static-method.slang

//TEST:COMPARE_COMPUTE(targets=all):

interface IHideout
{
	func getAnimalCount() -> int;
}

interface ISuperhero
{
	associatedtype Hideout : IHideout;

	static func getHideout() -> Hideout;
}

struct Batcave : IHideout
{
	var batCount : int;

	func getAnimalCount() -> int { return batCount; }
}

struct Batman : ISuperhero
{
	typealias Hideout = Batcave;

	static func getHideout() -> Batcave
	{
		var batcave : Batcave = Batcave(100);
		return batcave;
	}
}

func doIt<T:ISuperhero>() -> int
{
	return T.getHideout().getAnimalCount();
}

func test(val : int) -> int
{
	return doIt<Batman>();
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
