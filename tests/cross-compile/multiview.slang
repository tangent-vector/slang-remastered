// multiview.slang

// Confirm that the SPV_KHR_multiview and EXT_multiview extensions are compiled
// correctly

//TEST:SIMPLE(filecheck=SPIRV):-target spirv-asm -entry main -stage vertex
// SPIRV-DAG: OpCapability MultiView
// SPIRV-DAG: OpCapability Shader
// SPIRV: OpEntryPoint Vertex %main "main"
// SPIRV-DAG: OpDecorate %{{[A-Za-z0-9_]+}} BuiltIn ViewIndex
// SPIRV-DAG: OpDecorate %{{[A-Za-z0-9_]+}} BuiltIn Position

[shader("vertex")]
entry_point main([SystemValue("ViewID")] viewId : uint, [SystemValue("Position")] p : out float4)
{
  p = float4(float(viewId), 0, 0, 0);
}
