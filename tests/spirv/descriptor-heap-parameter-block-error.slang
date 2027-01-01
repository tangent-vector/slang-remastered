// Verify that DescriptorHandle<ParameterBlock<T>> is rejected at the front end
// because ParameterBlock<T> does not conform to IOpaqueDescriptor.
// This ensures that if IOpaqueDescriptor conformance rules change, CI catches
// whether ParameterBlock would then need to be handled in the legalize pass.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -entry main -stage compute -capability spvDescriptorHeapEXT

struct Uniforms { var x : uint; }

[shader("compute")]
[NumThreads(1, 1, 1)]
entry_point main(
    // CHECK: error[E38029]: type argument doesn't conform to interface
    // CHECK: type argument 'ParameterBlock<Uniforms>' does not conform
    // CHECK: required interface 'IOpaqueDescriptor'
    @Uniform input : DescriptorHandle<ParameterBlock<Uniforms>>,
    @Uniform output : DescriptorHandle<RWStructuredBuffer<uint>>)
{
    output[0] = getDescriptorFromHandle(input).x;
}
