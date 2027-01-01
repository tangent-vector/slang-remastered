//TEST:COMPARE_COMPUTE(targets=all):


//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IAdd
{
    func addf(u : int, v : int) -> int;
}

interface ISub
{
    func subf(u : int, v : int) -> int;
}

interface IAddAndSub : IAdd, ISub
{
}

struct Simple : IAddAndSub
{
    func addf(u : int, v : int) -> int
    {
        return u+v;
    }
    func subf(u : int, v : int) -> int
    {
        return u-v;
    }
}

func testAdd<T:IAdd>(t : T) -> int
{
    return t.addf(1, 1);
}

interface IAssoc
{
    associatedtype AT : IAdd;
}

struct AssocImpl : IAssoc
{
    typealias AT = Simple;
}

func testAdd2<T:IAssoc>(assoc : T) -> int
{
    var obj : T.AT = T.AT();
    return obj.addf(1, 1);
}

func testSub<T:ISub>(t : T, base : int) -> int
{
    return t.subf(base, 1);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var s : AssocImpl;

    // expected value: 1 + 1 = 2
	var outVal : int = testAdd2(s);
    var s1 : Simple;

    // expected value: 2 + (2-1) = 3
    outVal += testSub(s1, outVal);

	outputBuffer[dispatchThreadID.x] = outVal;
}
