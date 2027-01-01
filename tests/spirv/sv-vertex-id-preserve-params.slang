//TEST:SIMPLE(filecheck=SPIRV): -entry VertexMain -stage vertex -target spirv -preserve-params
//TEST:SIMPLE(filecheck=SPIRV): -entry VertexMain -stage vertex -target spirv -preserve-params

// Test for https://github.com/shader-slang/slang/issues/7689
// SV_VertexID combined with -preserve-params should not crash

// SPIRV: OpEntryPoint

[shader("vertex")]
entry_point VertexMain([SystemValue("VertexID")] vertexId : uint, [SystemValue("InstanceID")] instanceId : uint, [SystemValue("Position")] result : out float4)
{
    { result = float4(0.0); return; }
}