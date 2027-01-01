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
    return f(sin(x));
}

[BackwardDifferentiable]
func df(x : float) -> float
{
    return __fwd_diff(outerF)(DifferentialPair<float>(x, 1.0)).d; // 4*sin^3(x)
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Given f(x) = sin^2(x),
    // f'(x) = 2*sin(x)*cos(x)
    // f''(x) = 2*cos^2(x) - 2*sin^2(x)
    //

    // Expect f''(4) = -0.291
    {
        var p = diffPair(4.0, 0.0);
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
