//TEST:COMPARE_COMPUTE(targets=all):

// test specialization of nested generic functions

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IGetF
{
    func getF() -> float;
}

struct GetFImpl : IGetF
{
    func getF() -> float { return 1.0; }
}

struct GetFImpl2 : IGetF
{
    func getF() -> float { return -1.0; }
}

struct GenStruct<T : IGetF>
{
	var x : T;
	func genGet<U : IGetF>(y : U) -> float
    {
        return x.getF() + y.getF();
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;
    var obj1 : GenStruct<GetFImpl>;
    var obj2 : GetFImpl2;
	var outVal : float = obj1.genGet(obj2);
	outputBuffer[tid] = int(outVal);
}