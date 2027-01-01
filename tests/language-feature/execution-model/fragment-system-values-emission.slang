// Fragment shader system value coverage: SV_Position, SV_IsFrontFace,
// SV_SampleIndex, SV_PrimitiveID, SV_Coverage. Each carries
// stage-specific lowering rules that distinguish fragment from other
// stages.

// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X4576: Non system-generated input signature parameter () cannot appear after a system generated value.
//TEST:SIMPLE(filecheck=CHECK_SPIRV): -target spirv-asm -stage fragment -entry fragmentMain

struct FragInput
{
    [SystemValue("Position")] var position : float4;
    [SystemValue("IsFrontFace")] var isFrontFace : bool;
    [SystemValue("SampleIndex")] var sampleIndex : uint;
    [SystemValue("PrimitiveID")] var primId : uint;
}

[shader("fragment")]
entry_point fragmentMain(input : FragInput, [SystemValue("Coverage")] coverage : out uint, [SystemValue("Target")] result : out float4)
{
    coverage = input.isFrontFace ? 0xFFu : 0u;
    { result = float4(input.position.x, float(input.sampleIndex), float(input.primId), 1.0); return; }
}

// HLSL: each semantic surfaces literally.
// CHECK_HLSL-DAG: SV_Position
// CHECK_HLSL-DAG: SV_IsFrontFace
// CHECK_HLSL-DAG: SV_SampleIndex
// CHECK_HLSL-DAG: SV_PrimitiveID
// CHECK_HLSL-DAG: SV_Coverage

// GLSL: each lowers to a specific built-in.
// CHECK_GLSL-DAG: gl_FragCoord
// CHECK_GLSL-DAG: gl_FrontFacing
// CHECK_GLSL-DAG: gl_SampleID
// CHECK_GLSL-DAG: gl_PrimitiveID
// CHECK_GLSL-DAG: gl_SampleMask

// SPIRV: each lowers to a specific BuiltIn decoration.
// CHECK_SPIRV-DAG: BuiltIn FragCoord
// CHECK_SPIRV-DAG: BuiltIn FrontFacing
// CHECK_SPIRV-DAG: BuiltIn SampleId
// CHECK_SPIRV-DAG: BuiltIn PrimitiveId
// CHECK_SPIRV-DAG: BuiltIn SampleMask
