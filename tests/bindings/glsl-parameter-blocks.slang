//TEST:SIMPLE(filecheck=CHECK): -profile ps_5_0 -entry main -target spirv-assembly

// CHECK: OpDecorate %gTest Binding 0
// CHECK: OpDecorate %gTest DescriptorSet 0

struct Test
{
    var a : float4;
	var t : Texture2D;
	var s : SamplerState;
}

param gTest : ParameterBlock<Test>;

[shader("fragment")]
entry_point main(uv : float2, result : out float4)
{
	{ result = gTest.a + gTest.t.Sample(gTest.s, uv); return; }
}
