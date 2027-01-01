//TEST:SIMPLE(filecheck=SPVDH): -target spirv -capability spvDescriptorHeapEXT

// SPVDH-DAG: %[[SIZEOF:[a-zA-Z0-9_]+]] = OpConstantSizeOfEXT {{.*}}
// SPVDH-DAG: OpDecorateId {{.*}} ArrayStrideIdEXT %[[SIZEOF]]

// SPVDH-DAG: OpDecorate {{.*}} BuiltIn ResourceHeapEXT
// SPVDH-DAG: OpBufferPointerEXT {{.*}}; NonWritable 

param t : StructuredBuffer<int>.Handle;
param output : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    output[0] = t[0];
}