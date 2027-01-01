// Matrix fields in interface implementations exercise composite-of-composite
// AnyValue packing. Matrices are stored internally as arrays of column vectors,
// so each matrix field requires nested marshalling of its vector elements.
// Covers float2x2, float3x3, and float4x4 with non-diagonal entries to
// catch row/column ordering bugs in the packed representation.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IMatField
{
    func readElemA() -> float;
    func readElemB() -> float;
    func readElemC() -> float;
    func computeTrace() -> float;
    func transformAndSum() -> float;
    func extraCheck() -> float;
}

struct Small2x2 : IMatField
{
    var mat : float2x2;

    func readElemA() -> float { return mat[0][0]; }
    func readElemB() -> float { return mat[0][1]; }
    func readElemC() -> float { return mat[1][0]; }
    func computeTrace() -> float { return mat[0][0] + mat[1][1]; }

    func transformAndSum() -> float
    {
        var v : float2 = float2(1.0, 1.0);
        var r : float2 = mul(mat, v);
        return r.x + r.y;
    }

    func extraCheck() -> float
    {
        return mat[0][0] * mat[1][1] - mat[0][1] * mat[1][0];
    }
}

struct Upper3x3 : IMatField
{
    var rotation : float3x3;

    func readElemA() -> float { return rotation[0][1]; }
    func readElemB() -> float { return rotation[2][1]; }
    func readElemC() -> float { return rotation[1][1]; }
    func computeTrace() -> float { return rotation[0][0] + rotation[1][1] + rotation[2][2]; }

    func transformAndSum() -> float
    {
        var v : float3 = float3(1.0, 1.0, 1.0);
        var r : float3 = mul(rotation, v);
        return r.x + r.y + r.z;
    }

    func extraCheck() -> float { return rotation[0][1]; }
}

struct Shear4x4 : IMatField
{
    var transform : float4x4;

    func readElemA() -> float { return transform[0][3]; }
    func readElemB() -> float { return transform[1][2]; }
    func readElemC() -> float { return transform[2][3]; }

    func computeTrace() -> float
    {
        return transform[0][0] + transform[1][1] + transform[2][2] + transform[3][3];
    }

    func transformAndSum() -> float
    {
        var v : float4 = float4(1.0, 1.0, 1.0, 1.0);
        var r : float4 = mul(transform, v);
        return r.x + r.y + r.z + r.w;
    }

    func extraCheck() -> float { return transform[1][2]; }
}

func makeMat(id : int) -> IMatField
{
    switch (id)
    {
    case 0:
    {
        var a : Small2x2;
        a.mat = float2x2(
            3.0, 1.0,
            2.0, 5.0);
        return a;
    }
    case 1:
    {
        var b : Upper3x3;
        b.rotation = float3x3(
            1.0, 2.0, 0.0,
            0.0, 3.0, 0.0,
            0.0, 1.0, 5.0);
        return b;
    }
    default:
    {
        var c : Shear4x4;
        c.transform = float4x4(
            1.0, 0.0, 0.0, 5.0,
            0.0, 1.0, 3.0, 6.0,
            0.0, 0.0, 1.0, 7.0,
            0.0, 0.0, 0.0, 1.0);
        return c;
    }
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // Small2x2: [[3,1],[2,5]], det=13, trace=8
    var a = makeMat(id);
    outputBuffer[0] = a.readElemA();
    // CHECK: 3.0
    outputBuffer[1] = a.readElemB();
    // CHECK: 1.0
    outputBuffer[2] = a.readElemC();
    // CHECK: 2.0
    outputBuffer[3] = a.computeTrace();
    // CHECK: 8.0
    outputBuffer[4] = a.transformAndSum();
    // CHECK: 11.0
    outputBuffer[5] = a.extraCheck();
    // CHECK: 13.0

    // Upper3x3: [[1,2,0],[0,3,0],[0,1,5]], trace=9
    var b = makeMat(id + 1);
    outputBuffer[6] = b.readElemA();
    // CHECK: 2.0
    outputBuffer[7] = b.readElemB();
    // CHECK: 1.0
    outputBuffer[8] = b.readElemC();
    // CHECK: 3.0
    outputBuffer[9] = b.computeTrace();
    // CHECK: 9.0
    outputBuffer[10] = b.transformAndSum();
    // CHECK: 12.0
    outputBuffer[11] = b.extraCheck();
    // CHECK: 2.0

    // Shear4x4: identity + shear(1,2)=3 + translation(5,6,7), trace=4
    var c = makeMat(id + 2);
    outputBuffer[12] = c.readElemA();
    // CHECK: 5.0
    outputBuffer[13] = c.readElemB();
    // CHECK: 3.0
    outputBuffer[14] = c.readElemC();
    // CHECK: 7.0
    outputBuffer[15] = c.computeTrace();
    // CHECK: 4.0
    outputBuffer[16] = c.transformAndSum();
    // CHECK: 25.0
    outputBuffer[17] = c.extraCheck();
    // CHECK: 3.0
}
