//TEST:SIMPLE: -O0 -target spirv -entry main -stage compute -validate-ir -o 13074-static-resource-conditional-write-without-read.hlsl

param textures : Texture2D<float4>[1];
param chooseTexture : bool;
@Strand var cachedTexture : Texture2D<float4>;
param output : RWStructuredBuffer<uint>;

[noinline]
func maybeInitialize()
{
    if (chooseTexture)
        cachedTexture = textures[0];
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    // `maybeInitialize` leaves `cachedTexture` uninitialized on one path, but this entry point
    // never reads it. The call alone must not produce an uninitialized-value diagnostic.
    maybeInitialize();
    output[0] = 1;
}
