//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[ForwardDifferentiable]
func g(x : float3x3, y : float3x3) -> float3x3
{
    var a : float3x3 = x + y;
    var b : float3x3 = x - y;
    return a * b + 2 * x * y;
}

[ForwardDifferentiable]
func h(x : float2x2, y : float2x2) -> float
{
    let t = mul(x, y);
    return t[0][0] + t[0][1] + t[1][0] + t[1][1];
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : float3x3 = float3x3(2.0);
    var b : float3x3 = float3x3(1.5);
    var da : float3x3 = float3x3(1.0);

    outputBuffer[0] = __fwd_diff(g)(
                          diffPair(a, da),
                          diffPair(b, da)).d._11; // Expect: 8

    var l : float2x2 = float2x2(1.0, 2.0, 3.0, 4.0);
    var r : float2x2 = float2x2(10.0, 11.0, 12.0, 13.0);
    var d : float2x2 = float2x2(1.0, 0.0, 1.0, 1.0);

    //float2x2 epsilon = d * 0.001f;
    //outputBuffer[1] = (h(l + epsilon, r + epsilon) - h(l - epsilon, r - epsilon)) / (epsilon[0][0] * 2.0));

    outputBuffer[1] = __fwd_diff(h)(diffPair(l, d), diffPair(r, d)).d; // Expect 83.0
}
