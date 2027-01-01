//TEST:SIMPLE(diag=CHECK,exit-code=0): -target spirv -entry computeMain -stage compute

// This test checks initialization across entry-point control flow. The C++ target can represent
// local resource storage, so the expected analysis diagnostic is not replaced by a target-legality
// error.

param textures : Texture2D<float4>[1];
param output : RWStructuredBuffer<float4>;
param selectTexture : bool;
@Strand var selectedTexture : Texture2D<float4>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    if (selectTexture)
        selectedTexture = textures[0];
    output[0] = selectedTexture.Load(int3(0, 0, 0));
//CHECK:                            ^ possible use of uninitialized variable
//CHECK:                            ^ variable 'selectedTexture' may be uninitialized on some paths; it is only conditionally assigned
}
