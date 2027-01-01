// row-major.slang

//TEST:COMPARE_COMPUTE(targets=all):-output-using-type -xslang -matrix-layout-row-major

//TEST_INPUT:cbuffer(data=[1.0 0.0 0.0 0.0  0.0 1.0 0.0 0.0  0.0 0.0 1.0 0.0 10.0 20.0 30.0 1.0]):name matrixBuffer
param matrixBuffer : ConstantBuffer<float4x4>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name output
param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var v : float4 = float4(1, 2, 3, 1);

    var M : float4x4 = matrixBuffer;

    var r : float4 = mul(v, M);

    output[0] = r.x;
    output[1] = r.y;
    output[2] = r.z;
    output[3] = r.w;
}
