//TEST:SIMPLE(filecheck=SPV): -target spirv -bindless-space-index 101

// SPV: OpDecorate %__slang_resource_heap{{.*}} Binding 1
// SPV: OpDecorate %__slang_resource_heap{{.*}} DescriptorSet 101
// SPV: OpImageSample

param t : StructuredBuffer<DescriptorHandle<Sampler2D>>;
param buffer : DescriptorHandle<RWStructuredBuffer<float4>>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    (*buffer)[0] = t[0].SampleLevel(float2(0.0), 0.0);
}