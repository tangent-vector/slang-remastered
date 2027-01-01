// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X4575: reading uninitialized value
//TEST:SIMPLE(diag=CHECK,exit-code=0,no-downstream-validation): -O0 -target spirv -entry main -stage compute -validate-ir

param textures : Texture2D<float4>[1];
param output : RWStructuredBuffer<float4>;
@Strand var cachedTexture : Texture2D<float4>;

[noinline]
func readThenReplace()
{
    output[0] = cachedTexture.Load(int3(0, 0, 0));
    cachedTexture = textures[0];
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    readThenReplace();
//CHECK:           ^ use of uninitialized variable
//CHECK:           ^ use of uninitialized variable 'cachedTexture'
// The call reads the incoming value and then definitely assigns a replacement, so later reads are
// valid.
    output[1] = cachedTexture.Load(int3(0, 0, 0));
}
