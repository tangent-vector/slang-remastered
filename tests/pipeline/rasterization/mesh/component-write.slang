// component-write.slang

// This tests that writing to individual components of the output struct works

//TEST:SIMPLE(filecheck=SPIRV):-target spirv-asm -profile glsl_450+GL_EXT_mesh_shader -entry main -stage mesh
// SPIRV-DAG: OpCapability MeshShadingEXT
// SPIRV-DAG: OpCapability Shader
// SPIRV-DAG: OpExtension "SPV_EXT_mesh_shader"
// SPIRV: OpEntryPoint MeshEXT %main "main"
// SPIRV-DAG: OpExecutionMode %main OutputPrimitivesEXT 1
// SPIRV-DAG: OpExecutionMode %main OutputVertices 3
// SPIRV-DAG: OpExecutionMode %main LocalSize 3 1 1
// SPIRV-DAG: OpExecutionMode %main OutputTrianglesEXT
// SPIRV-DAG: OpDecorate %{{[A-Za-z0-9_]+}} BuiltIn LocalInvocationIndex
// SPIRV-DAG: OpDecorate %{{[A-Za-z0-9_]+}} BuiltIn Position
// SPIRV-DAG: OpDecorate %verts_color Location 0
// SPIRV-DAG: OpDecorate %{{[A-Za-z0-9_]+}} BuiltIn PrimitiveTriangleIndicesEXT

@Compile let positions : float2[3] = float2[3](float2(0.0, -0.5),
  float2(0.5, 0.5),
  float2(-0.5, 0.5));

@Compile let colors : float3[3] = float3[3](float3(1.0, 1.0, 0.0),
  float3(0.0, 1.0, 1.0),
  float3(1.0, 0.0, 1.0));

struct Vertex
{
  [SystemValue("Position")] var pos : float4;
  var color : float3;
}

@Compile let MAX_VERTS : uint = 3;
@Compile let MAX_PRIMS : uint = 1;

[shader("mesh")]
[outputtopology("triangle")]
[numthreads(3, 1, 1)]
entry_point main(
    [SystemValue("GroupIndex")] tig : uint,
    verts : OutputVertices<Vertex, MAX_VERTS>,
    triangles : OutputIndices<uint3, MAX_PRIMS>
    )
{
    let numVertices : uint = 3;
    let numPrimitives : uint = 1;
    SetMeshOutputCounts(numVertices, numPrimitives);

    if(tig < numVertices) {
        verts[tig].pos = float4(positions[tig], 0, 1);
        verts[tig].color = colors[tig];
    }

    if(tig < numPrimitives) {
        triangles[tig] = uint3(0,1,2);
    }
}

