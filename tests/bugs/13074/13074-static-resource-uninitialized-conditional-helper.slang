//TEST:SIMPLE(diag=CHECK,exit-code=0): -O0 -target spirv -entry computeMain -stage compute -validate-ir

// This test checks initialization through the call graph. The C++ target can represent local
// resource storage, so the expected analysis diagnostic is not replaced by a target-legality
// error.

param textures : Texture2D<float4>[1];
param output : RWStructuredBuffer<float4>;
param chooseTexture : bool;
@Strand var cachedTexture : Texture2D<float4>;

[noinline]
func maybeInitialize()
{
    if (chooseTexture)
        cachedTexture = textures[0];
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    maybeInitialize();
    output[0] = cachedTexture.Load(int3(0, 0, 0));
//CHECK:                          ^ possible use of uninitialized variable
//CHECK:                          ^ variable 'cachedTexture' may be uninitialized on some paths; it is only conditionally assigned
}
