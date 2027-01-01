//TEST:SIMPLE(filecheck=CHECK): -target spirv -stage compute -entry computeMain -bindless-space-index 0

// Test that we get a warning when the requested bindless space index is unavailable.

// CHECK: warning{{.*}}39012
param t : StructuredBuffer<DescriptorHandle<Sampler2D>>;
param buffer : DescriptorHandle<RWStructuredBuffer<float4>>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    (*buffer)[0] = t[0].SampleLevel(float2(0.0), 0.0);
}

