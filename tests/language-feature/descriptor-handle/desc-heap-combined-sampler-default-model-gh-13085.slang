// Positive companion to desc-heap-combined-sampler-gh-13085.slang for shader-slang/slang#13085.
// On the default SPIR-V and GLSL bindless model a combined texture-sampler is a single native
// descriptor loaded by one heap index (getDescriptorFromDynamicResourceHeap reads only `.x`), so
// building one from a single-index `ResourceDescriptorHeap[i]` handle must keep compiling -- the
// rejection is scoped to the targets that consume a separate sampler index. The `SPV`/`GLSL` checks
// below confirm the guard does not fire on the default model: the shader still compiles. They do not
// assert which heap slot is loaded. The SPIR-V run also passes `-warnings-as-errors all`, so the
// guards must stay warning-clean on plain SPIR-V -- in particular they must not force an implicit
// `spvDescriptorHeapEXT` capability upgrade (E41012). Direct `_Texture`, `.Handle`, and non-combined
// resource conversions are all covered here, WITHOUT spvDescriptorHeapEXT.

//TEST:SIMPLE(filecheck=SPV): -target spirv-asm -stage fragment -entry main -profile spirv_1_6 -warnings-as-errors all

[shader("fragment")]
entry_point main(coordinate : float3, [SystemValue("Target")] result : out float4)
{
    var tex : Texture2D<float4> = ResourceDescriptorHeap[3];
    var samp : SamplerState = SamplerDescriptorHeap[4];

    var volume : Sampler3D = ResourceDescriptorHeap[11];

    var handle : Sampler3D.Handle = ResourceDescriptorHeap[12];
    var volume2 : Sampler3D = handle;

    //SPV: OpEntryPoint
    //GLSL: void main
    { result = tex.SampleLevel(samp, coordinate.xy, 0.0)
        + volume.SampleLevel(coordinate, 0.0)
        + volume2.SampleLevel(coordinate, 0.0); return; }
}
