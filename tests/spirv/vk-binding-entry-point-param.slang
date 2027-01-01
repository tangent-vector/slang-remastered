//TEST:SIMPLE(filecheck=CHECK):-target spirv-asm -entry main -stage compute

param globalSink : RWStructuredBuffer<float>;

struct Params
{
    var data : RWStructuredBuffer<float>;
}

[numthreads(32, 1, 1)]
[shader("compute")]
entry_point main(
    [vk.binding(/* binding */ 0, /* set */ 1)]
    a : StructuredBuffer<float>,
    [vk.binding(/* binding */ 3, /* set */ 2)]
    b : RWStructuredBuffer<float>,
    [vk.binding(/* binding */ 0, /* set */ 4)]
    params : ParameterBlock<Params>,
    c : RWStructuredBuffer<float>,
    [vk.binding(/* binding */ 2, /* set */ 0)]
    d : RWStructuredBuffer<float>,
)
{
    globalSink[0] = a[0];
    params.data[0] = a[0];
    b[0] = a[0];
    c[0] = a[0];
    d[0] = a[0];
}

// CHECK-DAG: OpDecorate %globalSink Binding 0
// CHECK-DAG: OpDecorate %globalSink DescriptorSet 0
// CHECK-DAG: OpDecorate %entryPointParams_a Binding 0
// CHECK-DAG: OpDecorate %entryPointParams_a DescriptorSet 1
// CHECK-DAG: OpDecorate %entryPointParams_b Binding 3
// CHECK-DAG: OpDecorate %entryPointParams_b DescriptorSet 2
// CHECK-DAG: OpDecorate %entryPointParams_params_data Binding 0
// CHECK-DAG: OpDecorate %entryPointParams_params_data DescriptorSet 4
// CHECK-DAG: OpDecorate %entryPointParams_c Binding 1
// CHECK-DAG: OpDecorate %entryPointParams_c DescriptorSet 0
// CHECK-DAG: OpDecorate %entryPointParams_d Binding 2
// CHECK-DAG: OpDecorate %entryPointParams_d DescriptorSet 0
