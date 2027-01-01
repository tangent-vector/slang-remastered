//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry vs_main -entry mesh_main -entry ps_main -profile glsl_450+spirv_1_4

// Regression test for https://github.com/shader-slang/slang/issues/10872
// A single shared struct with SV_Position used across vertex, mesh, and pixel
// entry points must produce separate gl_Position variables for vertex (float4)
// and mesh (float4[N]) because the pointee types differ.

// CHECK-DAG: OpDecorate %gl_Position BuiltIn Position
// CHECK-DAG: OpDecorate %gl_Position_0 BuiltIn Position

struct Interp
{
    [SystemValue("Position")] var position : float4;
    var normal : float3;
    var uv : float2;
}

[shader("vertex")]
entry_point vs_main([SystemValue("VertexID")] vid : uint, result : out Interp)
{
    var o : Interp;
    o.position = float4(float(vid), 0, 0, 1);
    o.normal = float3(0, 1, 0);
    o.uv = float2(0, 0);
    { result = o; return; }
}

[outputtopology("triangle")]
[numthreads(3, 1, 1)]
[shader("mesh")]
entry_point mesh_main(
    [SystemValue("GroupIndex")] tig : uint,
    verts : OutputVertices<Interp, 3>,
    triangles : OutputIndices<uint3, 1>)
{
    SetMeshOutputCounts(3, 1);
    if (tig < 3)
    {
        var v : Interp;
        v.position = float4(float(tig), 0, 0, 1);
        v.normal = float3(0, 1, 0);
        v.uv = float2(0, 0);
        verts[tig] = v;
    }
    if (tig < 1)
    {
        triangles[tig] = uint3(0, 1, 2);
    }
}

[shader("pixel")]
entry_point ps_main(interp : Interp, [SystemValue("Target", 0)] result : out float4)
{
    { result = interp.position; return; }
}
