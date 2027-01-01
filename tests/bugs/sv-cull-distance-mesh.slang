//TEST:SIMPLE(filecheck=CHECK): -target spirv

// Test that SV_CullDistance can be used as output in mesh shaders.

// CHECK: OpCapability CullDistance
// CHECK: OpDecorate %gl_CullDistance BuiltIn CullDistance

struct Vertex
{
    [SystemValue("Position")] var position : float4;
    [SystemValue("CullDistance")] var cull_dst : float[2];
}

[shader("mesh")]
[numthreads(16, 1, 1)]
[outputtopology("triangle")]
entry_point main_mesh(
    [SystemValue("GroupID")] groupId : uint,
    [SystemValue("GroupThreadID")] threadId : uint,
    verts : OutputVertices<Vertex, 1>,
    indices : OutputIndices<uint3, 1>,
)
{
    if (threadId == 0)
    {
        SetMeshOutputCounts(1, 1);
        verts[0].position = float4(0, 0, 0, 1);
        verts[0].cull_dst[0] = 1.0;
        verts[0].cull_dst[1] = 1.0;
        indices[0] = uint3(0, 0, 0);
    }
}
