// vk-texture-indexing.slang

//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage fragment
//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage fragment

struct Params
{
    var textures : Texture2D<float>[10];
    var sampler : SamplerState;
}

param gParams : ParameterBlock<Params>;

func fetchData(coords : uint2, index : uint) -> float
{
    return gParams.textures[NonUniformResourceIndex(index)][coords];
}

[shader("fragment")]
entry_point main(
	uv : uint3, [SystemValue("Target")] result : out float4)
{
    // CHECK: OpDecorate %{{.*}} NonUniform
    // CHECK: OpImageFetch
    var v : float = fetchData(uv.xy, uv.z);
    { result = float4(v); return; }
}
