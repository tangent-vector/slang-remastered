// Check that a helper given a combined texture-sampler with a never-written sampler or texture still
// reads the defined texture or samples with the defined sampler extracted from it, and that
// removing a sample through the never-written handle keeps the helper's other effects. The sample
// through the never-written sampler is behind a condition that is false at runtime, so every
// result checked here is defined.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -xslang -Wno-41016
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -xslang -g -xslang -Wno-41016

//TEST_INPUT:ubuffer(data=[0], stride=4):name=flags
param flags : RWStructuredBuffer<uint>;
//TEST_INPUT: Texture2D(size=4, content = one):name gTexture
param gTexture : Texture2D<float4>;
//TEST_INPUT: Sampler:name gSampler
param gSampler : SamplerState;
//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float4>;

func readTextureAndWrite(combined : Sampler2D<float4>) -> float4
{
    outputBuffer[2] = float4(1, 2, 3, 4);
    var result : float4 = combined.__getTexture().Load(int3(0));
    if (flags[0] != 0)
        result += combined.SampleLevel(float2(0), 0);
    return result;
}

func useSampler(combined : Sampler2D<float4>) -> float4
{
    return gTexture.SampleLevel(combined.__getSampler(), float2(0), 0);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var s : SamplerState;
    var t : Texture2D<float4>;
    outputBuffer[0] = readTextureAndWrite(__makeCombinedTextureSampler(gTexture, s));
    outputBuffer[1] = useSampler(__makeCombinedTextureSampler(t, gSampler));
    // CHECK: 1.0
    // CHECK-NEXT: 1.0
    // CHECK-NEXT: 1.0
    // CHECK-NEXT: 1.0
    // CHECK-NEXT: 1.0
    // CHECK-NEXT: 1.0
    // CHECK-NEXT: 1.0
    // CHECK-NEXT: 1.0
    // CHECK-NEXT: 1.0
    // CHECK-NEXT: 2.0
    // CHECK-NEXT: 3.0
    // CHECK-NEXT: 4.0
}
