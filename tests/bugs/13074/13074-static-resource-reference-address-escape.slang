//TEST:SIMPLE(diag=CHECK): -target spirv -entry main -stage compute -validate-ir

param inputTexture : Texture2D<float4>;
param output : RWStructuredBuffer<float4>;
@Strand var cachedTexture : Texture2D<float4> = inputTexture;
@Strand var retainedAddress : Texture2D<float4>*;

[noinline]
func retainAddress(value : ref Texture2D<float4>)
{
    retainedAddress = &value;
}

[noinline]
func exposeCachedTexture()
{
    retainAddress(cachedTexture);
//CHECK:         ^ address use may observe the identity of mutable resource storage
//CHECK:         ^ the program may retain the address of mutable resource variable 'cachedTexture' or observe its storage identity; replacing the variable with function-local storage might change that behavior
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    exposeCachedTexture();
    output[0] = (*retainedAddress).Load(int3(0, 0, 0));
}
