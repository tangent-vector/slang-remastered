//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK: OpPtrAccessChain

struct MeshVertex {
    var Pos : float3;
    var TexCoord : float2;
}
struct MeshData { 
    var ModelMat : float4x4;
    var Vertices : MeshVertex[];
}
struct DispatchParams {
    var Mesh : MeshData*;
    var Dest : float3*;
}

[vk.push_constant] param pc : DispatchParams;

[shader("compute")]
[numthreads(64)]
entry_point ComputeMain([SystemValue("DispatchThreadID")] tid : uint) {
    pc.Dest[tid] = pc.Mesh->Vertices[tid].Pos;
}