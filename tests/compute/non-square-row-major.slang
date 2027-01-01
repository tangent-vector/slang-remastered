// non-square-row-major.slang

// Note! This test doesn't work on CUDA or CPU targets, because both these targets
// assume matrices are tightly packed, whereas GPU targets align rows to 16 bytes.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=ALIGNED):-output-using-type -xslang -matrix-layout-row-major

// matrix<R, C>
//TEST_INPUT:cbuffer(data=[1.0 2.0 3.0 4.0 5.0 6.0 0.0 0.0  10.0 20.0 0.0 0.0 ]):name matrixBuffer
param matrixBuffer : ConstantBuffer<float3x2>;

//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name output
param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var v : float3 = float3(1, 2, 1);

    var M : float3x2 = matrixBuffer;

    var r : float2 = mul(v, M);

    // ALIGNED: 21
    // ALIGNED: 34

    // PACKED: 12
    // PACKED: 16
    output[0] = r.x;
    output[1] = r.y;
}
