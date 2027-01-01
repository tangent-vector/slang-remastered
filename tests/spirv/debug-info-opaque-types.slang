//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage fragment -g2
//TEST:SIMPLE(filecheck=SEPARATE):-target spirv -entry main -stage fragment -g2 -separate-debug-info -separate-debug-info-output debug-info-opaque-types.dbg.spv

param texture : Texture2D;
param sampler : SamplerState;

// Bindless descriptor handles, so the `DescriptorHandle<T>` wrapper types appear in the emitted
// debug information; each wraps a distinct opaque resource kind.
struct Bindless
{
    var textureHandle : DescriptorHandle<Texture2D>;
    var samplerHandle : DescriptorHandle<SamplerState>;
}

param bindless : StructuredBuffer<Bindless>;

struct Empty
{}

// Keep the empty struct in the emitted debug information so it can serve as a non-opaque control.
[noinline]
func preserveEmptyType(value : Empty, result : float4) -> float4
{
    return result;
}

[shader("fragment")]
entry_point main(uv : float2, [SystemValue("Target")] result : out float4)
{
    var ordinary : Empty;
    var handles : Bindless = bindless[0];
    var bindlessSample : float4 = handles.textureHandle.Sample(handles.samplerHandle, uv);
    { result = preserveEmptyType(ordinary, texture.Sample(sampler, uv) + bindlessSample); return; }
}

// CHECK-DAG: %[[DEBUG_INFO_NONE:[0-9]+]] = OpExtInst %void %{{[0-9]+}} DebugInfoNone
// CHECK-DAG: %[[TEXTURE_NAME:[0-9]+]] = OpString "Texture2D"
// CHECK-DAG: %[[TEXTURE_LINKAGE_NAME:[0-9]+]] = OpString "@Texture2D"
// CHECK-DAG: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugTypeComposite %[[TEXTURE_NAME]] %uint_0 %{{[0-9]+}} %uint_0 %uint_0 %{{[0-9]+}} %[[TEXTURE_LINKAGE_NAME]] %[[DEBUG_INFO_NONE]] %uint_131072{{$}}
// CHECK-DAG: %[[SAMPLER_NAME:[0-9]+]] = OpString "SamplerState"
// CHECK-DAG: %[[SAMPLER_LINKAGE_NAME:[0-9]+]] = OpString "@SamplerState"
// CHECK-DAG: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugTypeComposite %[[SAMPLER_NAME]] %uint_0 %{{[0-9]+}} %uint_0 %uint_0 %{{[0-9]+}} %[[SAMPLER_LINKAGE_NAME]] %[[DEBUG_INFO_NONE]] %uint_131072{{$}}
// CHECK-DAG: %[[EMPTY_NAME:[0-9]+]] = OpString "Empty"
// CHECK-DAG: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugTypeComposite %[[EMPTY_NAME]] %uint_1 %{{[a-zA-Z0-9_]+}} %{{[a-zA-Z0-9_]+}} %{{[a-zA-Z0-9_]+}} %{{[a-zA-Z0-9_]+}} %[[EMPTY_NAME]] %uint_0 %uint_131072{{$}}

// Each DescriptorHandle<T> wrapper must get its own name/linkage OpString: the two descriptor
// kinds would otherwise have identical unnamed DebugTypeComposite metadata, indistinguishable
// in a debugger.
// CHECK-DAG: %[[TEX_HANDLE_NAME:[0-9]+]] = OpString "DescriptorHandle<Texture2D>"
// CHECK-DAG: %[[TEX_HANDLE_LINKAGE:[0-9]+]] = OpString "@DescriptorHandle<Texture2D>"
// CHECK-DAG: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugTypeComposite %[[TEX_HANDLE_NAME]] %uint_0 %{{[0-9]+}} %uint_0 %uint_0 %{{[0-9]+}} %[[TEX_HANDLE_LINKAGE]] %[[DEBUG_INFO_NONE]] %uint_131072{{$}}
// CHECK-DAG: %[[SAMP_HANDLE_NAME:[0-9]+]] = OpString "DescriptorHandle<SamplerState>"
// CHECK-DAG: %[[SAMP_HANDLE_LINKAGE:[0-9]+]] = OpString "@DescriptorHandle<SamplerState>"
// CHECK-DAG: %{{[0-9]+}} = OpExtInst %void %{{[0-9]+}} DebugTypeComposite %[[SAMP_HANDLE_NAME]] %uint_0 %{{[0-9]+}} %uint_0 %uint_0 %{{[0-9]+}} %[[SAMP_HANDLE_LINKAGE]] %[[DEBUG_INFO_NONE]] %uint_131072{{$}}

// SEPARATE-NOT: DebugInfoNone
// SEPARATE-NOT: DebugTypeComposite
// SEPARATE: DebugBuildIdentifier
// SEPARATE-NOT: DebugInfoNone
// SEPARATE-NOT: DebugTypeComposite
