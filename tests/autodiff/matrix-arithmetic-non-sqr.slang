//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[Differentiable]
func h_outer(a : float, b : float, c : float) -> float
{
    let m2 : float3x2 = float3x2(2 * a, 0.0,
        0.0, 3 * b,
        0.0, 5 * c);

    let m1 : float3x3 = float3x3(1.0f);
    return h(m1, m2);
}

[Differentiable]
func h(x : float3x3, y : float3x2) -> float
{
    let res = mul(x, y);
    return dot(mul(res, float2(1.0)), float3(1.0));
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Do a bwd_diff test for h_outer
    var dpa = diffPair(1.0f, 0.0f);
    var dpb = diffPair(1.0f, 0.0f);
    var dpc = diffPair(1.0f, 0.0f);
    bwd_diff(h_outer)(dpa, dpb, dpc, 1.0f);

    outputBuffer[1] = dpa.d;
    outputBuffer[2] = dpb.d;
    outputBuffer[3] = dpc.d;

    // CHECK: type: float
    // CHECK: 6.0
    // CHECK: 9.0
    // CHECK: 15.0
}
