// TODO(#15028): Remove `no-downstream-validation` when #15028 is fixed.
// The GLSL uses `gl_InstanceIndex` in a pixel shader, and glslang rejects it.
//TEST:SIMPLE(filecheck=SPIRV): -entry main -target spirv

// HLSL-DAG: main
// HLSL-DAG: SV_InstanceID

// GLSL-DAG: main
// GLSL-DAG: gl_InstanceIndex

// SPIRV: OpEntryPoint
// SPIRV-NOT: BuiltIn InstanceIndex

// We require 1 `Flat` for the fragment input `uint`
// SPIRV: OpDecorate %{{[1-9][0-9]*}} Flat
// SPIRV-NOT: OpDecorate %{{[1-9][0-9]*}} Flat


struct PSInput
{
    [SystemValue("InstanceID")] var vInstance : uint;
	var color : float4;
}

[shader("pixel")]
entry_point main(input : PSInput, [SystemValue("TARGET")] result : out float4)
{
	{ result = input.color + float(input.vInstance).xxxx; return; }
}
