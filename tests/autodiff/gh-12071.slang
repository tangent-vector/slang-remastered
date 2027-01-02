//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[Differentiable]
func weightedIdentity(x : float3) -> float
{
    var numerator : float3 = float3(0.0);
    var denominator : float = 0.0;
    [MaxIters(1)]
    for (var i : int = 0; i < 1; ++i)
    {
        var weight : float = x.x;
        numerator += x * weight;
        denominator += weight;
    }
    var result : float3 = numerator / denominator;
    return result.x + result.y + result.z;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var pair = diffPair(float3(0.3, 0.7, -0.2));
    bwd_diff(weightedIdentity)(pair, 1.0);
    outputBuffer[0] = pair.d.x;
    outputBuffer[1] = pair.d.y;
    outputBuffer[2] = pair.d.z;

    // weightedIdentity(x) is x.x + x.y + x.z, so its gradient is (1, 1, 1).
    // CHECK: 1.0
    // CHECK: 1.0
    // CHECK: 1.0
}
