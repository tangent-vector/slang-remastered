// Regression for #9011: arrays of resource-bearing parameter groups must legalize to valid SPIR-V.
// Covers the three confirmed resource types (Sampler2D, Texture2D, SamplerState) both as a
// resource-only and as a mixed bytes+resource element, plus literal vs. dynamic indexing,
// `TextureBuffer`, and a by-value copy of an indexed element.

//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -entry fragmentMain -stage fragment
// The fix lives in shared type legalization, so also guard the GLSL path (which previously
// segfaulted on this shape and is buildable without a GPU via glslang).

struct OnlySampler2D
{
    var tex : Sampler2D;
}
param s2dInputs : ConstantBuffer<OnlySampler2D>[1]; // exact issue #9011 shape: literal index

struct OnlyTexture2D
{
    var t : Texture2D;
}
param texInputs : ConstantBuffer<OnlyTexture2D>[1];

struct OnlySamplerState
{
    var s : SamplerState;
}
param sampInputs : ConstantBuffer<OnlySamplerState>[1];

struct MixedSampler2D
{
    var tint : float4;
    var tex : Sampler2D;
}
param mixedS2dInputs : ConstantBuffer<MixedSampler2D>[1]; // pair(ordinary, implicitDeref(special)) shape

struct MixedTexture2D
{
    var tint : float4;
    var t : Texture2D;
}
param mixedTexInputs : ConstantBuffer<MixedTexture2D>[1];

struct MixedSamplerState
{
    var tint : float4;
    var s : SamplerState;
}
param mixedSampInputs : ConstantBuffer<MixedSamplerState>[1];

// Multi-element array with a dynamic index (the element address is computed, not constant-folded).
param dynInputs : ConstantBuffer<OnlySampler2D>[4];

// `TextureBuffer`, another uniform parameter-group kind.
param tbInputs : TextureBuffer<OnlySampler2D>[2];

param g_tex : Texture2D; // for sampling with the sampler-only cases

[shader("fragment")]
entry_point fragmentMain(uv : float2, i : uint, [SystemValue("Target")] result : out float4)
{
    var acc : float4 = s2dInputs[0].tex.Sample(uv);
    acc += texInputs[0].t.Load(int3(int2(uv), 0));
    acc += g_tex.Sample(sampInputs[0].s, uv);

    acc += mixedS2dInputs[0].tex.Sample(uv) * mixedS2dInputs[0].tint;
    acc += mixedTexInputs[0].t.Load(int3(int2(uv), 0)) * mixedTexInputs[0].tint;
    acc += g_tex.Sample(mixedSampInputs[0].s, uv) * mixedSampInputs[0].tint;

    acc += dynInputs[i].tex.Sample(uv);
    acc += tbInputs[i].tex.Sample(uv);

    // By-value copy of a dynamically indexed element (a load of the whole parameter group, then a
    // field access on the copy) — a distinct legalization path from indexing in place.
    var copy : OnlySampler2D = dynInputs[i];
    acc += copy.tex.Sample(uv);
    { result = acc; return; }
}

// The `[1]` element count must survive on a split-out resource array (the bug collapsed the
// array), the resource-only sampler must sample, and the mixed `Texture2D` must fetch.
// CHECK-DAG: OpTypeArray %{{[A-Za-z0-9_]+}} %int_1
// CHECK-DAG: OpTypeSampledImage
// CHECK-DAG: OpImageSampleImplicitLod
// CHECK-DAG: OpImageFetch

// On GLSL the resource-bearing element survives as an array of combined samplers that is sampled.
// GLSL-DAG: uniform sampler2D {{.*}}s2dInputs_tex{{.*}}[1]
// GLSL-DAG: texture((s2dInputs_tex
