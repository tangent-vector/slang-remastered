// Loading a texture field, or a homogeneous fixed-size array of texture fields, from a parameter
// block copies resource identities. It does not read resource contents or non-resource parameter
// data, so moving either initializer to the start of each entry point preserves its behavior.

//TEST:SIMPLE: -target spirv -entry main -stage compute -validate-ir -o 13074-resource-initializer-parameter-block-field.hlsl

struct Resources
{
    var texture : Texture2D<float4>;
    var textures : Texture2D<float4>[2];
}

param resources : ParameterBlock<Resources>;
@Strand var cachedTexture : Texture2D<float4> = resources.texture;
@Strand var cachedTextures : Texture2D<float4>[2] = resources.textures;
param output : RWStructuredBuffer<float4>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    output[0] = cachedTexture.Load(int3(0, 0, 0)) + cachedTextures[1].Load(int3(0, 0, 0));
}
