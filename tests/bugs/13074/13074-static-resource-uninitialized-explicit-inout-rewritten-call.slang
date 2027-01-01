//TEST:SIMPLE(diag=CHECK,exit-code=0): -O0 -target spirv -entry main -stage compute -validate-ir

param textures : Texture2D<float4>[1];
param output : RWStructuredBuffer<float4>;
param initializeTexture : bool;
@Strand var cachedTexture : Texture2D<float4>;
@Strand var fallbackTexture : Texture2D<float4> = textures[0];

[noinline]
func maybeInitialize(value : inout Texture2D<float4>)
{
    if (initializeTexture)
        value = textures[0];

    // Because this function reads `fallbackTexture` by name, legalization adds a parameter for
    // that resource. The original call also passes `cachedTexture` as its explicit argument. When we
    // rebuild the call, we must preserve the explicit argument and append the generated one.
    output[0] = fallbackTexture.Load(int3(0, 0, 0));
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    maybeInitialize(cachedTexture);
//CHECK:           ^ use of uninitialized variable
//CHECK:           ^ use of uninitialized variable 'cachedTexture'
    output[1] = cachedTexture.Load(int3(0, 0, 0));
//CHECK:                          ^ possible use of uninitialized variable
//CHECK:                          ^ variable 'cachedTexture' may be uninitialized on some paths; it is only conditionally assigned
}
