// nested-component-write.slang

// This tests that writing to individual components nested structs works for
// mesh shader outputs.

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
// SPIRV-DAG: OpDecorate %verts_foo_bar_baz_color Location 0
// SPIRV-DAG: OpDecorate %{{[A-Za-z0-9_]+}} BuiltIn PrimitiveTriangleIndicesEXT

struct Foo
{
    [SystemValue("Position")] var pos : float4;
    var bar : Bar;
}

struct Bar
{
    var baz : Baz;
}

struct Baz
{
    var color : float3;
}

struct Vertex
{
    var foo : Foo;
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
    SetMeshOutputCounts(3, 1);

    if(tig < 3) {
        verts[tig].foo.pos = float4(0, 0, 0, 1);
        verts[tig].foo.bar.baz.color = float3(1, 2, 3);
    }

    if(tig < 1) {
        triangles[tig] = uint3(0,1,2);
    }
}

