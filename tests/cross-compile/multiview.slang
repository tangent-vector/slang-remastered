// multiview.slang

// Confirm that the SPV_KHR_multiview and EXT_multiview extensions are compiled
// correctly

//TEST:SIMPLE(filecheck=SPIRV):-target spirv-asm -entry main -stage vertex
// SPIRV-DAG: OpCapability MultiView
// SPIRV-DAG: OpCapability Shader
// SPIRV: OpEntryPoint Vertex %main "main"
// SPIRV-DAG: OpDecorate %{{[A-Za-z0-9_]+}} BuiltIn ViewIndex
// SPIRV-DAG: OpDecorate %{{[A-Za-z0-9_]+}} BuiltIn Position

void main(uint viewId : SV_ViewID, out float4 p : SV_Position)
{
  p = float4(viewId, 0, 0, 0);
}
