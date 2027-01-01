//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):-xslang -matrix-layout-row-major
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):-xslang -matrix-layout-column-major

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var matrix2x2_1 : float2x2 = float2x2(1, 2, 3, 4);
    var vector4_1 : float4 = float4(matrix2x2_1);

    var vector4_2 : float4 = float4(1, 2, 3, 4);
    var matrix2x2_2 : float2x2 = float2x2(vector4_2);

    outputBuffer[0] = uint(true
        && all(vector4_1 == float4(1, 2, 3, 4))
        && all(matrix2x2_2[0] == float2(1,2))
        && all(matrix2x2_2[1] == float2(3,4))
    );
    //BUF: 1
}
