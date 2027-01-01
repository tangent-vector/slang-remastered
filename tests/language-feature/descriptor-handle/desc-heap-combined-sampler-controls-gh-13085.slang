// Control cases for shader-slang/slang#13085: the explicit two-index combined handle
// `Sampler3D.Handle(uint2(...))` and separate non-combined `Texture3D`/`SamplerState` descriptors are
// valid, because each supplies every heap index it needs; both must compile.

//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -stage fragment -entry main -profile spirv_1_6 -capability spvDescriptorHeapEXT

[shader("fragment")]
entry_point main(coordinate : float3, [SystemValue("Target")] result : out float4)
{
    var volume : Sampler3D = Sampler3D.Handle(uint2(11, 5));
    var a : float4 = volume.SampleLevel(coordinate, 0.0);

    var tex : Texture3D<float4> = ResourceDescriptorHeap[11];
    var samp : SamplerState = SamplerDescriptorHeap[7];
    var b : float4 = tex.SampleLevel(samp, coordinate, 0.0);

    // The legitimate forms must load the requested heap slots: resource-heap index 11, and
    // sampler-heap indices 5 (explicit combined) and 7 (separate sampler).
    //CHECK-DAG: OpUntypedAccessChainKHR{{.*}}slang_resourceHeap{{.*}}%uint_11
    //CHECK-DAG: OpUntypedAccessChainKHR{{.*}}slang_samplerHeap{{.*}}%uint_5
    //CHECK-DAG: OpUntypedAccessChainKHR{{.*}}slang_samplerHeap{{.*}}%uint_7
    { result = a + b; return; }
}
