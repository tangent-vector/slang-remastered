// column-major.slang

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-Xslang -matrix-layout-column-major

// This data is in column major layout order....
//TEST_INPUT:cbuffer(data=[1.0 0.0 0.0 10.0  0.0 1.0 0.0 20.0  0.0 0.0 1.0 30.0  0.0 0.0 0.0 1.0]):name matrixBuffer

param matrixBuffer : ConstantBuffer<float4x4>;

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name output
param output : RWStructuredBuffer<uint>;

func floatCheck(data : float, valueToCheckFor : float) -> bool
{
    return data < (valueToCheckFor + 0.001) && data > valueToCheckFor - 0.001;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var v : float4 = float4(1, 2, 3, 1);

    var M1 : float4x4 = matrixBuffer;

    var r : float4 = mul(v, M1);

    var M2 : float4x4 = mul(M1, M1);

    var M3 : float4x4 = float4x4(
            1.0, 0.0, 0.0, 10.0,
            0.0, 1.0, 0.0, 20.0,
            0.0, 0.0, 1.0, 30.0,
            0.0, 0.0, 0.0, 1.0
        );

    output[0] = uint(true
            && floatCheck(r.x, 11)
            && floatCheck(r.y, 22)
            && floatCheck(r.z, 33)
            && floatCheck(r.w, 1)

            && floatCheck(M1[3][0], 10)

            && floatCheck(M2[3][0], 20)
            && floatCheck(M2._41, 20)
            && floatCheck(M2._41_32[0], 20)
            && floatCheck(M2._33_42[0], 1)
            && floatCheck(M2._42_33[0], 40)

            && floatCheck(M3[0][3], 10)
        );
    //BUF: 1
}
