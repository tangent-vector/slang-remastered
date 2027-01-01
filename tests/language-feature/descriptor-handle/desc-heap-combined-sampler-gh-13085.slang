// shader-slang/slang#13085: on targets whose combined-sampler lowering consumes a separate sampler
// index (HLSL and SPIR-V with `spvDescriptorHeapEXT`), a combined texture-sampler cannot be built
// from a single-index `ResourceDescriptorHeap[i]` handle -- doing so would silently default the
// sampler to heap slot 0. Both single-index conversion paths must be rejected (E41400) under those
// targets. Default SPIR-V and GLSL read a single native combined descriptor and are exercised as a
// positive case in desc-heap-combined-sampler-default-model-gh-13085.slang.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -stage fragment -entry main -profile spirv_1_6 -capability spvDescriptorHeapEXT

[shader("fragment")]
entry_point main(coordinate : float3, [SystemValue("Target")] result : out float4)
{
    // Site 1: the `_Texture` type's own single-index initializer.
    //CHECK: error[E41400]
    //CHECK: Cannot initialize a combined texture-sampler from a single ResourceDescriptorHeap index{{.*}}load the texture and sampler separately from ResourceDescriptorHeap and SamplerDescriptorHeap
    var volume : Sampler3D = ResourceDescriptorHeap[11];

    // Site 2: the `.Handle` (DescriptorHandle<T>) single-index initializer.
    //CHECK: error[E41400]
    //CHECK: its .Handle cannot be built from a single ResourceDescriptorHeap index{{.*}}.Handle(uint2(resourceIndex, samplerIndex))
    var handle : Sampler3D.Handle = ResourceDescriptorHeap[12];
    var volume2 : Sampler3D = handle;

    { result = volume.SampleLevel(coordinate, 0.0) + volume2.SampleLevel(coordinate, 0.0); return; }
}
