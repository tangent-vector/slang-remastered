//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IAdd
{
    func addf(u : float, v : float) -> float;
}

interface ISub
{
    func subf(u : float, v : float) -> float;
}

interface IAddAndSub
{
    func addf(u : float, v : float) -> float;
    func subf(u : float, v : float) -> float;
}

struct Simple : IAdd, ISub, IAddAndSub
{
    func addf(u : float, v : float) -> float
    {
        return u+v;
    }
    func subf(u : float, v : float) -> float
    {
        return u-v;
    }
}

func testAddSub<T:IAddAndSub>(t : T) -> float
{
    return t.subf(t.addf(1.0, 1.0), 1.0);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var s : Simple;
	var outVal : float = testAddSub(s);
	outputBuffer[dispatchThreadID.x] = outVal;
}