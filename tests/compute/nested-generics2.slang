//TEST:COMPARE_COMPUTE(targets=all):

// test specialization of nested generic functions

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IBRDF
{
    func getF() -> float;
}

interface ILight
{
    func illum<B:IBRDF>(b : B) -> float;
}

struct B0 : IBRDF
{
    func getF() -> float { return 1.0; }
}

struct L0 : ILight
{
    func illum<B:IBRDF>(b : B) -> float { return b.getF(); }
}

struct L1<L:ILight> : ILight
{
    var l : L;
    func illum<BXX:IBRDF>(bxx : BXX) -> float { return l.illum<BXX>(bxx); }
}


[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;
    var light : L1<L0>;
    var b0 : B0;
	var outVal : float = light.illum<B0>(b0);
	outputBuffer[tid] = int(outVal);
}