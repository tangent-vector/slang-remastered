//TEST:SIMPLE(filecheck=CHECK): -profile ps_5_0 -entry main -target spirv-assembly
//TEST:SIMPLE(filecheck=CHECK): -profile ps_5_0 -entry main -target spirv-assembly

// Ensure that we can lower to `imageStore` correctly.

param t : RWTexture2D<float4>;

func writeColor(v : float3)
{
    t[uint2(0,0)].xyz += v;
}

[shader("fragment")]
entry_point main([SystemValue("Target")] result : out float4)
{
    // CHECK: OpImageRead
    // CHECK: OpImageWrite
	writeColor(float3(1.0));
	{ result = float4(0); return; }
}
