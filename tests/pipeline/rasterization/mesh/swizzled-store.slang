// component-write.slang

// This tests that writing to individual components of the output struct works

//TEST:SIMPLE(filecheck=SPIRV):-target spirv-asm -profile sm_6_5 -entry main -stage mesh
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
// SPIRV-DAG: OpDecorate %{{[A-Za-z0-9_]+}} BuiltIn PrimitiveTriangleIndicesEXT

@Compile let MAX_VERTS : uint = 3;
@Compile let MAX_PRIMS : uint = 1;

[shader("mesh")]
[outputtopology("triangle")]
[numthreads(3, 1, 1)]
entry_point main(
    [SystemValue("GroupIndex")] tig : uint,
    [SystemValue("Position")] verts : OutputVertices<float4, MAX_VERTS>,
    triangles : OutputIndices<uint3, MAX_PRIMS>
    )
{
    let numVertices : uint = 3;
    let numPrimitives : uint = 1;
    SetMeshOutputCounts(numVertices, numPrimitives);

    if(tig < numVertices) {
        verts[tig].wz = float2(1, 0);
        verts[tig].x = 0;
        verts[tig].y = 0;
    }

    if(tig < numPrimitives) {
        triangles[tig] = uint3(0,1,2);
    }
}

