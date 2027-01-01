// Regression test for shader-slang/slang#12680: SubpassInput indexed from a descriptor heap under
// spvDescriptorHeapEXT must lower to a subpass-data image descriptor fetched from the resource heap.

//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -stage fragment -entry main -profile spirv_1_6 -capability spvDescriptorHeapEXT

struct Push { var colorIndex : uint; var depthIndex : uint; }
[vk.push_constant] param push : ConstantBuffer<Push>;

[shader("fragment")]
entry_point main([SystemValue("Target", 0)] result : out float4)
{
    // CHECK-DAG: OpCapability InputAttachment
    // OpTypeImage operands are: sampled-type, Dim, Depth, Arrayed, MS, Sampled, Format. Here
    // Depth=2 (no depth indication), Arrayed=0, MS=0 (single) / MS=1 (multisampled), Sampled=2
    // (read without a sampler), Format=Unknown.
    // CHECK-DAG: %[[IMG:[A-Za-z0-9_]+]] = OpTypeImage %float SubpassData 2 0 0 2 Unknown
    // CHECK-DAG: %[[IMG_MS:[A-Za-z0-9_]+]] = OpTypeImage %float SubpassData 2 0 1 2 Unknown
    // CHECK-DAG: %[[ARR:[A-Za-z0-9_]+]] = OpTypeRuntimeArray %[[IMG]]
    // CHECK-DAG: %[[ARR_MS:[A-Za-z0-9_]+]] = OpTypeRuntimeArray %[[IMG_MS]]
    // CHECK-DAG: OpUntypedAccessChainKHR %{{[A-Za-z0-9_]+}} %[[ARR]] %slang_resourceHeap
    // CHECK-DAG: OpUntypedAccessChainKHR %{{[A-Za-z0-9_]+}} %[[ARR_MS]] %slang_resourceHeap
    // The multisampled read carries a Sample image operand; the single-sampled read does not.
    // CHECK-DAG: OpImageRead %{{[A-Za-z0-9_]+}} %{{[A-Za-z0-9_]+}} %{{[A-Za-z0-9_]+}} Sample %{{[A-Za-z0-9_]+}}
    var color : SubpassInput<float4> = ResourceDescriptorHeap[push.colorIndex];
    var depth : SubpassInputMS<float4> = ResourceDescriptorHeap[push.depthIndex];
    { result = color.SubpassLoad() + depth.SubpassLoad(0); return; }
}
