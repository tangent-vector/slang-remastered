//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[BackwardDifferentiable]
func f(x : float) -> float
{
    return x * x;
}

[BackwardDifferentiable]
func outerF(x : float) -> float
{
    return f(x * x);
}

[BackwardDifferentiable]
func df(x : float) -> float
{
    return __fwd_diff(outerF)(DifferentialPair<float>(x, 1.0)).d; // 4*x^3
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Given f(x) = x^4,
    // f''(x) = 12 * x^2
    // Expect f''(4) = 192
    var p = diffPair(4.0, 1.0);
    __bwd_diff(df)(p, 1.0);
    outputBuffer[0] = p.d;
}
