//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[BackwardDifferentiable]
func f(x : float) -> float
{
    return sin(x) + x * x;
}

[BackwardDifferentiable]
func outerF(x : float) -> float
{
    return f(pow(x, 3));
}

[BackwardDifferentiable]
func df(x : float) -> float
{
    return __fwd_diff(outerF)(DifferentialPair<float>(x, 1.0)).d; // x^3 + x^6
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Given f(x) = sin(x^3) + x^6
    // f'(x) = cos(x^3)*(3*x^2) + 6*x^5
    // f''(x) = 6*cos(x^3)*x - 9*sin(x^3)*(x^4) + 30*x^4
    //

    // Expect f''(4) = -0.291
    {
        var p = diffPair(1.0, 0.0);
        __bwd_diff(df)(p, 1.0);
        outputBuffer[0] = p.d;
    }

    // Expect f''(4) = -0.653643
    {
        var p = diffPair(2.0, 0.0);
        __bwd_diff(df)(p, 0.5);
        outputBuffer[1] = p.d;
    }
}
