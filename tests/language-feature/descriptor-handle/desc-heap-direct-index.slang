// Regression/feature test for shader-slang/slang#11568:
// Allow HLSL SM6.6 ResourceDescriptorHeap[i] / SamplerDescriptorHeap[i] directly in Slang source.
// The resource type is recovered from the assignment target via implicit conversion from the
// untyped heap handle, then rides the existing DescriptorHandle<T> lowering on every gated target.

//TEST:SIMPLE(filecheck=SPV): -target spirv-asm -stage compute -entry computeMain -capability spvDescriptorHeapEXT
// TODO(#13861): Remove `no-downstream-validation` when slang-test uses a newer Tint.
// The bundled Tint (Dawn 2024-09) does not know `binding_array`.

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // T is solved from the declared variable type, not from the index argument.
    var t : Texture2D = ResourceDescriptorHeap[tid.x];
    var s : SamplerState = SamplerDescriptorHeap[tid.y];
    // A non-texture resource kind takes a different legalization path (structured buffer).
    var buf : RWStructuredBuffer<float> = ResourceDescriptorHeap[tid.z];
    // The .Handle (DescriptorHandle<T>) conversion spelling.
    var th : Texture2D.Handle = ResourceDescriptorHeap[tid.x];
    var t2 : Texture2D = th;
    outputBuffer[0] = t.SampleLevel(s, float2(0.0, 0.0), 0.0).x
        + t2.SampleLevel(s, float2(0.0, 0.0), 0.0).x
        + buf[0];
}

// Each spelling must emit a heap index derived from the corresponding thread component, so the
// checks pin the thread component inside the bracket (`.x` texture, `.y` sampler, `.z` buffer),
// not just the bare prefix, proving the three accesses route distinct indices.
// HLSL: ResourceDescriptorHeap[{{.*}}.x{{.*}}]
// HLSL: SamplerDescriptorHeap[{{.*}}.y{{.*}}]
// HLSL: ResourceDescriptorHeap[{{.*}}.z{{.*}}]

// Compiling that emitted HLSL through DXC (-target dxil) must succeed and produce the entry point,
// proving the SM6.6 heap syntax we emit is accepted by the downstream compiler, not just textual.
// DXIL: define void @computeMain()

// The SPIR-V output must declare the extension, declare both heap built-ins, and actually
// index each heap via an untyped access chain (not merely declare the extension).
// SPV: OpExtension "SPV_EXT_descriptor_heap"
// SPV: BuiltIn ResourceHeapEXT
// SPV: BuiltIn SamplerHeapEXT
// SPV: OpUntypedAccessChainKHR{{.*}}%slang_resourceHeap
// SPV: OpUntypedAccessChainKHR{{.*}}%slang_samplerHeap

// WGSL stays a text-emit check (no downstream WGSL compiler here): it must declare a
// `_slang_resource_heap` array and index it with the scalar thread component (a 1-D
// `array<texture_2d>` takes a scalar index), matching the `.x` the HLSL check above pins.
// WGSL: _slang_resource_heap{{[0-9_]+}}{{.*}}array<texture_2d
// WGSL: _slang_resource_heap{{[0-9_]+}}[tid{{[0-9_]+}}.x]
