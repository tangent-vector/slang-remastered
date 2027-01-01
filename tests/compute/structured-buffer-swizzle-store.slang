//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4),name=buf
param buf : RWStructuredBuffer<float4>;

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var sum : float = 0.0f;

    buf[0].wxyz = float4(1.0, 0.0, 0.0, 0.0);
    sum += buf[0].w;

    buf[0].xwyz = float4(0.0, 1.0, 0.0, 0.0);
    sum += buf[0].w;

    buf[0].xywz = float4(0.0, 0.0, 1.0, 0.0);
    sum += buf[0].w;

    buf[0].xyzw = float4(0.0, 0.0, 0.0, 1.0);
    sum += buf[0].w;

    outputBuffer[0] = int(sum);
}
