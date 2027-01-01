//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry vertMain -entry meshMain -profile glsl_450+spirv_1_4

// Verify that vertex and mesh entry points get separate gl_Position variables
// when they have different types (float4 vs float4[3]).
// CHECK-DAG: OpDecorate %gl_Position BuiltIn Position
// CHECK-DAG: OpDecorate %gl_Position_0 BuiltIn Position
// CHECK-DAG: %gl_Position = OpVariable %_ptr_Output_v4float Output
// CHECK-DAG: %gl_Position_0 = OpVariable %_ptr_Output__arr_v4float_uint_3 Output

struct VOut
{
    [SystemValue("Position")] var pos : float4;
}

[shader("vertex")]
entry_point vertMain([SystemValue("VertexID")] vid : uint, result : out VOut)
{
    var o : VOut;
    o.pos = float4(float(vid), 0, 0, 1);
    { result = o; return; }
}

struct MeshVertex
{
    [SystemValue("Position")] var pos : float4;
}

[outputtopology("triangle")]
[numthreads(3, 1, 1)]
[shader("mesh")]
entry_point meshMain(
    [SystemValue("GroupIndex")] tig : uint,
    verts : OutputVertices<MeshVertex, 3>,
    triangles : OutputIndices<uint3, 1>)
{
    SetMeshOutputCounts(3, 1);
    if (tig < 3)
    {
        var v : MeshVertex;
        v.pos = float4(float(tig), 0, 0, 1);
        verts[tig] = v;
    }
    if (tig < 1)
    {
        triangles[tig] = uint3(0, 1, 2);
    }
}
