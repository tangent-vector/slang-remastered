// Arrays of vector types as impl fields combine array iteration with
// per-element vector packing. Each vector element occupies aligned storage,
// and the array layout must preserve this alignment for every element.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IMesh
{
    func getNormal(i : int) -> float3;
    func averageY() -> float;
}

struct QuadMesh : IMesh
{
    var normals : float3[4];

    func getNormal(i : int) -> float3 { return normals[i]; }

    func averageY() -> float
    {
        var s : float = 0.0;
        for (var i : int = 0; i < 4; i++)
            s += normals[i].y;
        return s * 0.25;
    }
}

struct LineMesh : IMesh
{
    var normals : float3[2];

    func getNormal(i : int) -> float3 { return normals[i]; }

    func averageY() -> float
    {
        return (normals[0].y + normals[1].y) * 0.5;
    }
}

func makeMesh(id : int) -> IMesh
{
    if (id == 0)
    {
        var m : QuadMesh;
        m.normals[0] = float3(1.0, 0.0, 0.0);
        m.normals[1] = float3(0.0, 1.0, 0.0);
        m.normals[2] = float3(0.0, 0.0, 1.0);
        m.normals[3] = float3(1.0, 1.0, 0.0);
        return m;
    }
    else
    {
        var m : LineMesh;
        m.normals[0] = float3(0.0, 3.0, 0.0);
        m.normals[1] = float3(0.0, 5.0, 0.0);
        return m;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // QuadMesh normals: (1,0,0), (0,1,0), (0,0,1), (1,1,0)
    var q = makeMesh(id);
    var n0 : float3 = q.getNormal(0);
    outputBuffer[0] = n0.x;
    // CHECK: 1.0
    outputBuffer[1] = n0.y;
    // CHECK: 0.0

    var n1 : float3 = q.getNormal(1);
    outputBuffer[2] = n1.y;
    // CHECK: 1.0

    var n2 : float3 = q.getNormal(2);
    outputBuffer[3] = n2.z;
    // CHECK: 1.0

    var n3 : float3 = q.getNormal(3);
    outputBuffer[4] = n3.x;
    // CHECK: 1.0

    outputBuffer[5] = q.averageY();
    // CHECK: 0.5

    // LineMesh normals: (0,3,0), (0,5,0)
    var l = makeMesh(id + 1);
    var ln0 : float3 = l.getNormal(0);
    outputBuffer[6] = ln0.y;
    // CHECK: 3.0

    var ln1 : float3 = l.getNormal(1);
    outputBuffer[7] = ln1.y;
    // CHECK: 5.0

    outputBuffer[8] = l.averageY();
    // CHECK: 4.0
}
