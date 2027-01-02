// Check that a helper that extracts the defined texture or sampler from a combined texture-sampler
// with a never-written sampler or texture reads the defined one, with or without optimization, and that
// SPIR-V has no `OpUndef` of the handle types.

//TEST:SIMPLE(filecheck=TEXTURE):-target spirv -entry textureInHelper -stage compute -O0
//TEST:SIMPLE(filecheck=TEXTURE):-target spirv -entry textureInHelper -stage compute
//TEST:SIMPLE(filecheck=SAMPLER):-target spirv -entry samplerInHelper -stage compute -O0
//TEST:SIMPLE(filecheck=SAMPLER):-target spirv -entry samplerInHelper -stage compute
//TEST:SIMPLE(filecheck=TEXTURE):-target spirv -entry textureThroughTwoHelpers -stage compute -O0
//TEST:SIMPLE(filecheck=TEXTURE):-target spirv -entry textureThroughTwoHelpers -stage compute
//TEST:SIMPLE(filecheck=DIMENSIONS):-target spirv -entry dimensionsInHelper -stage compute -O0
//TEST:SIMPLE(filecheck=DIMENSIONS):-target spirv -entry dimensionsInHelper -stage compute

// TEXTURE: %[[IMAGE:[A-Za-z0-9_]+]] = OpTypeImage %float 2D 2 0 0 1
// TEXTURE-NOT: OpUndef %[[IMAGE]]
// TEXTURE-DAG: %[[TEX:[A-Za-z0-9_]+]] = OpLoad %[[IMAGE]] %gTexture
// TEXTURE-DAG: OpImageFetch %v4float %[[TEX]]
// TEXTURE-NOT: OpUndef %[[IMAGE]]

// SAMPLER-DAG: %[[IMAGE:[A-Za-z0-9_]+]] = OpTypeImage %float 2D 2 0 0 1
// SAMPLER-DAG: %[[SMP:[A-Za-z0-9_]+]] = OpTypeSampler
// SAMPLER-NOT: OpUndef %[[IMAGE]]
// SAMPLER-NOT: OpUndef %[[SMP]]
// SAMPLER-DAG: %[[S:[A-Za-z0-9_]+]] = OpLoad %[[SMP]] %gSampler
// SAMPLER-DAG: OpSampledImage {{.*}} %[[S]]
// SAMPLER-NOT: OpUndef %[[IMAGE]]
// SAMPLER-NOT: OpUndef %[[SMP]]

// DIMENSIONS: %[[IMAGE:[A-Za-z0-9_]+]] = OpTypeImage
// DIMENSIONS-NOT: OpUndef %[[IMAGE]]
// DIMENSIONS-DAG: OpImageQuerySizeLod
// DIMENSIONS-DAG: OpImageQueryLevels
// DIMENSIONS: OpStore

param gTexture : Texture2D<float4>;
param gSampler : SamplerState;
param outputBuffer : RWStructuredBuffer<float4>;

func readTexture(combined : Sampler2D<float4>) -> float4
{
    return combined.__getTexture().Load(int3(0));
}

func useSampler(combined : Sampler2D<float4>) -> float4
{
    return gTexture.SampleLevel(combined.__getSampler(), float2(0), 0);
}

func forwardTexture(combined : Sampler2D<float4>) -> float4
{
    return readTexture(combined);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point textureInHelper()
{
    var s : SamplerState;
    outputBuffer[0] = readTexture(__makeCombinedTextureSampler(gTexture, s));
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point samplerInHelper()
{
    var t : Texture2D<float4>;
    outputBuffer[0] = useSampler(__makeCombinedTextureSampler(t, gSampler));
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point textureThroughTwoHelpers()
{
    var s : SamplerState;
    outputBuffer[0] = forwardTexture(__makeCombinedTextureSampler(gTexture, s));
}

func queryDimensions(combined : Sampler2D<float4>) -> float4
{
    var width : uint; var height : uint; var levels : uint;
    combined.GetDimensions(0, width, height, levels);
    return float4(float(width), float(height), float(levels), 0);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point dimensionsInHelper()
{
    var s : SamplerState;
    outputBuffer[0] = queryDimensions(__makeCombinedTextureSampler(gTexture, s));
}
