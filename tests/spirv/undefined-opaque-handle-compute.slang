// Check that a shader that samples a never-written texture only on a path that is not taken runs on
// Vulkan and returns the value that it computes without the texture.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -xslang -Wno-41016
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -xslang -g -xslang -Wno-41016

//TEST_INPUT:ubuffer(data=[0], stride=4):name=flags
param flags : RWStructuredBuffer<uint>;

//TEST_INPUT: Texture2D(size=4, content = one):name gTexture
param gTexture : Texture2D<float4>;

//TEST_INPUT: Sampler:name gSampler
param gSampler : SamplerState;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float4>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var t : Texture2D<float4>;
    var r : float4 = float4(1, 2, 3, 4);
    if (flags[0] != 0)
        r = t.SampleLevel(gSampler, float2(0), 0);
    outputBuffer[0] = r;
    outputBuffer[1] = gTexture.SampleLevel(gSampler, float2(0), 0);
    // CHECK: 1.0
    // CHECK-NEXT: 2.0
    // CHECK-NEXT: 3.0
    // CHECK-NEXT: 4.0
    // CHECK-NEXT: 1.0
    // CHECK-NEXT: 1.0
    // CHECK-NEXT: 1.0
    // CHECK-NEXT: 1.0
}
