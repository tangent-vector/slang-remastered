// A four-offset gather must give, in component i, the (i0, j0) texel (component w) of a gather with
// offset i: the Vulkan run checks the emulation against native ConstOffsets.
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT: Texture2D(size=8, content=gradient, mipMaps=1):name tex
param tex : Texture2D<float4>;
//TEST_INPUT: Sampler:name samp
param samp : SamplerState;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0], stride=4)
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var uv : float2 = float2(0.4375, 0.5625);
    var four : float4 = tex.GatherRed(samp, uv, int2(-1, 0), int2(1, 0), int2(0, 1), int2(1, -1));
    var each : float4 = float4(
        tex.GatherRed(samp, uv, int2(-1, 0)).w,
        tex.GatherRed(samp, uv, int2(1, 0)).w,
        tex.GatherRed(samp, uv, int2(0, 1)).w,
        tex.GatherRed(samp, uv, int2(1, -1)).w);
    // The offsets must matter: the plain gather differs.
    var plain : float4 = tex.GatherRed(samp, uv);

    // CHECK: 1
    // CHECK-NEXT: 1
    outputBuffer[0] = uint(all(four == each) ? 1 : 0);
    outputBuffer[1] = uint(any(four != plain) ? 1 : 0);
}
