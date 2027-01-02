// Test that push constants should not occupy the default
// space.

//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK-NOT: OpDecorate {{.*}} DescriptorSet 1

struct Data {
    var data : StructuredBuffer<uint4>;
    var output : RWStructuredBuffer<float>;
}
param gData : ParameterBlock<Data>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point taskMain(@Uniform a : uint)
{
    gData.output[0] = float(gData.data[0].x + a);
}
