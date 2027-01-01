// Mixed field types in interface implementations that go through dynamic dispatch.
// Impl A uses vectors + scalar (28 bytes), Impl B uses matrix + vectors (56 bytes),
// exercising different-sized AnyValue payloads and composite packing.
// Note: a struct with float3 preceding float3x3 (e.g. float3 + float3x3 + float)
// triggers a Metal compiler failure due to alignment, so Impl A avoids that
// layout. Impl B places the matrix first (float3x3 + float3 + float2) which
// compiles correctly on Metal.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IMixed
{
    func resultX() -> float;
    func resultY() -> float;
    func resultZ() -> float;
    func extraValue() -> float;
}

// 7 floats = 28 bytes (vectors + scalar)
struct VecScaled : IMixed
{
    var position : float3;
    var direction : float3;
    var scale : float;

    func resultX() -> float { return (position.x + direction.x) * scale; }
    func resultY() -> float { return (position.y + direction.y) * scale; }
    func resultZ() -> float { return (position.z + direction.z) * scale; }
    func extraValue() -> float { return scale; }
}

struct WorldOffset : IMixed
{
    var worldMatrix : float3x3;
    var translation : float3;
    var offset : float2;

    func resultX() -> float
    {
        var v : float3 = float3(1.0, 2.0, 3.0);
        var r : float3 = mul(worldMatrix, v) + translation;
        return r.x + offset.x;
    }

    func resultY() -> float
    {
        var v : float3 = float3(1.0, 2.0, 3.0);
        var r : float3 = mul(worldMatrix, v) + translation;
        return r.y + offset.y;
    }

    func resultZ() -> float
    {
        var v : float3 = float3(1.0, 2.0, 3.0);
        var r : float3 = mul(worldMatrix, v) + translation;
        return r.z;
    }

    func extraValue() -> float { return offset.x + offset.y; }
}

func makeMixed(id : int) -> IMixed
{
    if (id == 0)
    {
        var a : VecScaled;
        a.position = float3(1.0, 2.0, 3.0);
        a.direction = float3(3.0, 4.0, 9.0);
        a.scale = 0.5;
        return a;
    }
    else
    {
        var b : WorldOffset;
        b.worldMatrix = float3x3(
            1.0, 0.0, 2.0,
            0.0, 1.0, 0.0,
            0.0, 3.0, 1.0);
        b.translation = float3(10.0, 20.0, 30.0);
        b.offset = float2(0.5, 0.5);
        return b;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // VecScaled: (pos + dir) * scale = (1+3, 2+4, 3+9) * 0.5 = (2, 3, 6)
    var a = makeMixed(id);
    outputBuffer[0] = a.resultX();
    // CHECK: 2.0
    outputBuffer[1] = a.resultY();
    // CHECK: 3.0
    outputBuffer[2] = a.resultZ();
    // CHECK: 6.0
    outputBuffer[3] = a.extraValue();
    // CHECK: 0.5

    // WorldOffset: [[1,0,2],[0,1,0],[0,3,1]] * (1,2,3) + (10,20,30) + offset
    var b = makeMixed(id + 1);
    outputBuffer[4] = b.resultX();
    // CHECK: 17.5
    outputBuffer[5] = b.resultY();
    // CHECK: 22.5
    outputBuffer[6] = b.resultZ();
    // CHECK: 39.0
    outputBuffer[7] = b.extraValue();
    // CHECK: 1.0
}
