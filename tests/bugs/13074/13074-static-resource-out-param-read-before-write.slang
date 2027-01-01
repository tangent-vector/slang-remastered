//TEST:SIMPLE(diag=CHECK,exit-code=0): -O0 -target spirv -entry testMain -stage compute -validate-ir

param inputTexture : Texture2D<float4>;
param output : RWStructuredBuffer<float4>;
@Strand var cachedTexture : Texture2D<float4>;

[noinline]
func readThenReplace(value : out Texture2D<float4>)
{
    var address : Texture2D<float4>* = (Texture2D<float4>*)&value;
    output[0] = (*address).Load(int3(0, 0, 0));
//CHECK:                       ^ use of uninitialized out parameter
//CHECK:                       ^ use of uninitialized out parameter 'value'
    value = inputTexture;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point testMain()
{
    readThenReplace(cachedTexture);

    // The invalid read above observes the callee's uninitialized `out` temporary, not the caller's
    // `cachedTexture` value. A normal return copies the assigned whole value back, so the read after
    // the call is valid.
    output[1] = cachedTexture.Load(int3(0, 0, 0));
}
