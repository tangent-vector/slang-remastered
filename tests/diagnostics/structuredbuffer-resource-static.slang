//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -entry computeMain -stage compute

struct WithStaticTexture
{
    var color : float4;
    static @Strand var tex : Texture2D;
    var scale : float;
}

struct WithStaticSampler
{
    static @Strand var sampler : SamplerState;
    var uv : float2;
}

struct NestedWithStatic
{
    var data : WithStaticTexture;
    var value : float;
}

// These should NOT produce error E38204 because resources are static
//CHECK-NOT: E38204
param bufferWithStaticTexture : StructuredBuffer<WithStaticTexture>;

//CHECK-NOT: E38204
param bufferWithStaticSampler : StructuredBuffer<WithStaticSampler>;

//CHECK-NOT: E38204
param bufferNestedStatic : StructuredBuffer<NestedWithStatic>;

param output : RWStructuredBuffer<float4>;

param tex : Texture2D;
param sampler : SamplerState;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var i : uint = dispatchThreadID.x;

    WithStaticTexture.tex = tex;
    WithStaticSampler.sampler = sampler;

    // Use all non-static members and static resources
    var result : float4 = bufferWithStaticTexture[i].color * bufferWithStaticTexture[i].scale
                  + WithStaticTexture.tex.Sample(WithStaticSampler.sampler, bufferWithStaticSampler[i].uv)
                  + bufferNestedStatic[i].data.color * bufferNestedStatic[i].data.scale
                  + float4(bufferNestedStatic[i].value, 0, 0, 0);

    output[i] = result;
}

