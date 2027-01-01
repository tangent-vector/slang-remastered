//TEST:COMPARE_COMPUTE(targets=all):
// Not supported in LLVM: textures are not currently available

struct Param
{
    var tex : Texture2D;
    var samplerState : SamplerState;
    var base : float;
}

//TEST_INPUT:Texture2D(size=4, content = one):name=diffuseMap
param diffuseMap : Texture2D;
//TEST_INPUT: Sampler:name=samplerState
param samplerState : SamplerState;
//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

func run(p : Param) -> float4
{
    return p.tex.SampleLevel(p.samplerState, float2(0.0), 0) + p.base;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var p : Param;
    p.tex = diffuseMap;
    p.samplerState = samplerState;
    p.base = -0.5;
	var outVal : float4 = run(p);

    outputBuffer[0] = outVal.x;
	outputBuffer[1] = outVal.y;
	outputBuffer[2] = outVal.z;
	outputBuffer[3] = outVal.w;
}
