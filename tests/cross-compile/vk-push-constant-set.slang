// vk-push-constant.slang

// Test to confirm that a `[[vk::push_constant]]` buffer
// doesn't end up reserving `space=0` for global scope
// parameters and shifting a parameer block over to
// `space=1`.

//TEST:SIMPLE(filecheck=CHECK):-target spirv-assembly -entry main -stage fragment

struct S
{
	var v : float4;
}

[vk.push_constant]
param x : ConstantBuffer<S>;

// CHECK: OpDecorate %y Binding 0
// CHECK: OpDecorate %y DescriptorSet 0

param y : ParameterBlock<S>;

[shader("fragment")]
entry_point main([SystemValue("Target")] result : out float4)
{
    { result = x.v + y.v; return; }
}
