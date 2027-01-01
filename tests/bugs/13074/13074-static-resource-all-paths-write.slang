//TEST:SIMPLE: -O0 -target spirv -entry computeMain -stage compute -validate-ir -o 13074-static-resource-all-paths-write.cpp

// This test checks definite initialization across both branches of a helper. The C++ target can
// represent the resulting local resource storage, so target restrictions do not mask that check.

param textures : Texture2D<float4>[2];
param output : RWStructuredBuffer<float4>;
param chooseTexture : bool;
@Strand var cachedTexture : Texture2D<float4>;

[noinline]
func initialize()
{
    if (chooseTexture)
        cachedTexture = textures[0];
    else
        cachedTexture = textures[1];
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    initialize();
    output[0] = cachedTexture.Load(int3(0, 0, 0));
}
