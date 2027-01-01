//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[ForwardDifferentiable]
func mySqr(x : float) -> float
{
    return x * x;
}

[ForwardDifferentiable]
func f(x : float) -> float
{
    return mySqr(x * x);
}

[ForwardDifferentiable]
func df(x : float) -> float
{
    return fwd_diff(f)(DifferentialPair<float>(x, 1.0)).d;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Given f(x) = x^4,
    // f''(x) = 12 * x^2
    // Expect f''(4) = 192
    outputBuffer[0] = fwd_diff(df)(DifferentialPair<float>(4.0, 1.0)).d;
}
