//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IVertexInterpolant
{
    func getUV() -> float2;
}

interface IBRDFPattern
{
    func evalPattern<TVertexInterpolant:IVertexInterpolant>(interpolants : TVertexInterpolant) -> float;
}

struct StandardVertexInterpolant : IVertexInterpolant
{
    func getUV() -> float2 { return float2(0.5); }
}

struct MaterialPattern1 : IBRDFPattern
{
    var base : float;
    func evalPattern<TVertexInterpolant:IVertexInterpolant>(interpolants : TVertexInterpolant) -> float
    {
        var rs : float = base + interpolants.getUV().x;
        return rs;
    }
}

func test<TPattern : IBRDFPattern, TInterpolant: IVertexInterpolant>(pattern : TPattern, vertInterps : TInterpolant) -> float
{
    var rs : float = pattern.evalPattern<TInterpolant>(vertInterps);
    return rs;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var vertInterp : StandardVertexInterpolant;
    var mp1 : MaterialPattern1;
    mp1.base = 0.5;
	var outVal : float = test<MaterialPattern1, StandardVertexInterpolant>(mp1, vertInterp);
	outputBuffer[dispatchThreadID.x] = outVal;
}