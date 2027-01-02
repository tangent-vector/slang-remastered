//TEST:SIMPLE(filecheck=SPIRV): -target spirv


struct Test
{
//SPIRV: Offset 0
    var v0 : uint;

//SPIRV: Offset 4
// matrix always start on a new register
//SPIRV: MatrixStride 12
    var v1 : float3x3;
//SPIRV: Offset 40
// Non-matrix can pack with a partially filled register
    var v2 : uint;
}

param buffer : ConstantBuffer<Test, ScalarDataLayout>;

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func comp<T : IArithmetic, let N : int>(v1 : vector<T,N>, v2 : vector<T,N>) -> bool
{
    for (var i : uint = 0; i < uint(N); i++)
        if (v1[i] != v2[i])
            return false;

    return true;
}

[shader("compute")]
[numthreads(2, 2, 1)]
entry_point computeMain()
{
    // CHECK: 64
    outputBuffer[0] = (true
            && buffer.v0 == 1
            && comp(buffer.v1[0], float3(2, 3, 4))
            && comp(buffer.v1[1], float3(5, 6, 7))
            && comp(buffer.v1[2], float3(8, 9, 10))
            && buffer.v2 == 11
        ) ? 100 : 0;
}