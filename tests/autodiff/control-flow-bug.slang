//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[Differentiable] [PreferRecompute]
func fetch(uv : float2) -> float3
{
    if (uv.x > 0.5f)
    {
        if (uv.x > 0.7f)
            return float3(2.0) * uv.y;
        else
            return float3(1.0) * uv.y;
    }
    else
    {
        if (uv.x > 0.3f)
            return float3(4.0) * uv.y;
        else
            return float3(3.0) * uv.y;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var uv : float2 = float2(dispatchThreadID.xy) / float2(512, 512);
    var color : float3 = fetch(uv);
    outputBuffer[0] = color.x; // Expect: 0.0

    {
        var dpuv : DifferentialPair<float2> = diffPair(float2(0.6f));
        bwd_diff(fetch)(dpuv, float3(1.0f));

        outputBuffer[1] = dpuv.d.y; // Expect: 1.0 * 3 = 3
    }

    {
        var dpuv : DifferentialPair<float2> = diffPair(float2(0.8f));
        bwd_diff(fetch)(dpuv, float3(1.0f));

        outputBuffer[2] = dpuv.d.y; // Expect: 2.0 * 3 = 6
    }

    {
        var dpuv : DifferentialPair<float2> = diffPair(float2(0.1f));
        bwd_diff(fetch)(dpuv, float3(1.0f));

        outputBuffer[3] = dpuv.d.y; // Expect: 3.0 * 3 = 9
    }

    {
        var dpuv : DifferentialPair<float2> = diffPair(float2(0.4f));
        bwd_diff(fetch)(dpuv, float3(1.0f));

        outputBuffer[4] = dpuv.d.y; // Expect: 4.0 * 3 = 12
    }
}