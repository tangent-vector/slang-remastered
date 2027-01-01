//TEST:SIMPLE(filecheck=SPIRV):-target spirv -entry computeMain -stage compute

// Regression test for https://github.com/shader-slang/slang/issues/14378
// A `static const` global may alias a resource or sampler shader parameter, either
// directly, through a struct or array made only of resources and samplers, or by indexing
// an array of them.
// Such an initializer is not a runtime value and must not be diagnosed with E31226.

// SPIRV-NOT: E31226
// SPIRV: OpEntryPoint
// HLSL-NOT: E31226
// HLSL: computeMain
// CUDA-NOT: E31226
// CUDA: computeMain

param tex : Texture2D;
param tex2 : Texture2D;
param texParams : Texture2D[2];
param samp : SamplerState;
param outputBuffer : RWStructuredBuffer<float4>;

struct TexSampler
{
    var t : Texture2D;
    var s : SamplerState;
}

struct Params
{
    var t : Texture2D;
}
param pb : ParameterBlock<Params>;

@Compile let aliasTex : Texture2D = tex;
@Compile let aliasSamp : SamplerState = samp;
@Compile let s0 : TexSampler = TexSampler(tex, samp);
@Compile let texArray : Texture2D[2] = Texture2D[2](tex, tex2);
@Compile let aliasPbTex : Texture2D = pb.t;
@Compile let aliasElement : Texture2D = texParams[1];

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var uv : float2 = float2(0.5, 0.5);
    outputBuffer[0] = aliasTex.SampleLevel(aliasSamp, uv, 0);
    outputBuffer[1] = s0.t.SampleLevel(s0.s, uv, 0);
    outputBuffer[2] = texArray[1].SampleLevel(samp, uv, 0);
    outputBuffer[3] = aliasPbTex.SampleLevel(samp, uv, 0);
    outputBuffer[4] = aliasElement.SampleLevel(samp, uv, 0);
}
