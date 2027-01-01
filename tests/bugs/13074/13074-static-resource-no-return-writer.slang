// A helper that cannot return does not need to preserve the value supplied by its caller. The
// caller's uninitialized local must therefore not be copied into the helper.
//
//TEST:SIMPLE: -target spirv -entry main -stage compute -validate-ir -o 13074-static-resource-no-return-writer.hlsl

param inputTexture : Texture2D<float4>;
@Strand var cachedTexture : Texture2D<float4>;

[noinline]
func assignAndLoopForever()
{
    cachedTexture = inputTexture;
    for (;;)
    {
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    assignAndLoopForever();
}
