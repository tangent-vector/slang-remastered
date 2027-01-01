//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IBase
{
     associatedtype V;
     func sub(a0 : V, a1 : V) -> V;
}
interface ISimple
{
    associatedtype U : IBase;
    func add(v0 : U, v1 : U) -> U.V;
}

struct Val : IBase
{
    typealias V = int;
    var base : int;
    func sub(a0 : V, a1 : V) -> V
    {
        return a0 - a1 + base;
    }
}

struct Simple : ISimple
{
    typealias U = Val;
    func add(v0 : U, v1 : U) -> Val.V
    {
        return v0.sub(4, v1.sub(1,2));
    }
}

func test<T:ISimple>(simple : T, v0 : T.U, v1 : T.U) -> T.U.V
{
    return simple.add(v0, v1);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var s : Simple;
    var v0 : Val; var v1 : Val;
    v0.base = 1;
    v1.base = 2;
	var outVal : int = test<Simple>(s, v0, v1); // == 4.0
	outputBuffer[dispatchThreadID.x] = outVal;
}