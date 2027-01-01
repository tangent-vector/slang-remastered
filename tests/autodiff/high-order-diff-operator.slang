//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[Differentiable]
func mySqr(x : float) -> float
{
    return x * x;
}

[Differentiable]
func f(x : float) -> float
{
    return mySqr(x * x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Given f(x) = x^4,
    // f''(x) = 12 * x^2
    // Expect f''(4) = 192
    var t : float.Differential = 2;
    outputBuffer[0] = __fwd_diff(__fwd_diff(f))(
                          DifferentialPair<DifferentialPair<float>>(
                              DifferentialPair<float>(4.0, 1.0), DifferentialPair<float>(1.0, 0.0))) .d.d;

    // sin''(x) = cos'(x) = -sin(x).
    // Expect sin''(Pi/2) = -1.
    outputBuffer[1] = __fwd_diff(__fwd_diff(sin))(
                          DifferentialPair<DifferentialPair<float>>(
                              DifferentialPair<float>(float.getPi()/2, 1.0), DifferentialPair<float>(1.0, 0.0))).d.d;
}
