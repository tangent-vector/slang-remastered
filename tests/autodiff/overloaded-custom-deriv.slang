//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[ForwardDerivative(diff_f)]
func f(v : float) -> float
{
    return v * v;
}

func diff_f(v : DifferentialPair<float>) -> DifferentialPair<float>
{
    return diffPair(v.p * v.p, 2 * v.d * v.p);
}

[ForwardDerivative(diff_f)]
func f(v : float2) -> float2
{
    return v * v;
}

func diff_f(v : DifferentialPair<float2>) -> DifferentialPair<float2>
{
    return diffPair(v.p * v.p, float2(2 * v.d.x * v.p.x, 0.0));
}

[ForwardDifferentiable]
func test(v : float) -> float
{
    return f(v) + f(float2(v, v)).x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var p = diffPair(3.0, 1.0);
    let rs = __fwd_diff(test)(p);
    outputBuffer[0] = rs.d;
}
