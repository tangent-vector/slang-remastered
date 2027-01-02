//TEST:SIMPLE(filecheck=CHECK): -profile ps_5_0 -entry main -target spirv-assembly

// Ensure that we can lower to `imageAtomicAdd` correctly.

// CHECK: OpImageTexelPointer
// CHECK: OpAtomicIAdd

param t : RWTexture2D<uint>;

[shader("fragment")]
entry_point main([SystemValue("Target")] result : out float4)
{
	var u : uint;
	InterlockedAdd(t[uint2(0)], 1, u);
	{ result = float4(float(u)); return; }
}
