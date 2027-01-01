//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:type Material<1,2>

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IBRDF
{
    func compute() -> int;
}

interface IMaterial
{
    associatedtype TBRDF : IBRDF;
    func getBRDF() -> TBRDF;
}

struct BRDF<let A:int, let B:int> : IBRDF
{
    var c : int;
    func compute() -> int
    {
        return A+B;
    }
}

struct Material<let A:int, let B: int> : IMaterial
{
    typealias TBRDF = BRDF<A,B>;
    func getBRDF() -> TBRDF { var a : TBRDF; a.c = 0; return a; }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain<M : IMaterial>(
    @Uniform material : M,
    [SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var brdf : M.TBRDF = material.getBRDF();
	var outVal : int = brdf.compute();
	outputBuffer[dispatchThreadID.x] = outVal;
}
