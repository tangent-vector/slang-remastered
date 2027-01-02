//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IA
{
    func doThing(a : int) -> int;
}

interface IB : IA
{
    func anotherThing(a : int) -> int;
}

struct Struct : IB
{
    func doThing(a : int) -> int { return a + 1; }
    func anotherThing(a : int) -> int { return a * a; }
}

func doThing<B : IB>(b : B, c : int) -> int
{
    return b.doThing(c) + b.anotherThing(c);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

    var s : Struct;
    var v : int = doThing(s, int(tid));

	var inVal : float = float(tid + uint(v));

	outputBuffer[tid] = inVal;
}