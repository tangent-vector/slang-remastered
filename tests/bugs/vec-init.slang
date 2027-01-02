//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(4,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchID : uint2)
{
    var a : float = float(dispatchID.x) * 0.5f;
    var b : float = float(dispatchID.x) + 1.0f;

    var c2_0 : float2 = float2( a, b);

    var c3_0 : float3 = float3( a, b, a);
    var c3_1 : float3 = float3( float2(a, b), a);
    var c3_2 : float3 = float3( b, float2(a, b));

    var c4_0 : float4 = float4(a, b, a, b);
    var c4_1 : float4 = float4(float2(a, b), a, b);
    var c4_2 : float4 = float4(a, float2(b, a), b);
    var c4_3 : float4 = float4(a, b, float2(a, b));
    var c4_4 : float4 = float4(float2(a, b), float2(a, b));
    var c4_5 : float4 = float4(float3(a, b, a), a);
    var c4_6 : float4 = float4(a, float3(a, b, a));

    var r : float = c2_0.x +
        c3_0.y + c3_1.z + c3_2.x +
        c4_0.x + c4_1.x + c4_2.x + c4_3.x + c4_4.x + c4_5.x + c4_6.x;

    outputBuffer[dispatchID.x] = r;
}