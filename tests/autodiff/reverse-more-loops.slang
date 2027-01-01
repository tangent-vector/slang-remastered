//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer

param outputBuffer : RWStructuredBuffer<float>;

[BackwardDifferentiable]
func bsdf() -> float
{
    return 0.5;
}

[ForwardDerivativeOf(bsdf)]
func d_bsdf() -> DifferentialPair<float>
{
    return diffPair(0.5f, 1.0f);
}

[BackwardDerivativeOf(bsdf)]
func d_bsdf(dOut : float)
{
    outputBuffer[0] += dOut;
}

[BackwardDifferentiable]
func tracePath() -> float
{
    var thp : float = 1.0;
    var L : float = 0.0;

    var depth : uint = 0;

    for (var i : int = 0; i < 3; ++i)
    {
        if (depth <= 2)
        {
            thp = thp * bsdf();

            L = thp * 1.0;

            if (depth >= 2) break;

            depth = depth + 1;
        }
        else
        {
            L = 0.0;
        }
    }

    return L;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        __bwd_diff(tracePath)(1.0); // Expect: 1.0 in outputBuffer[0]
    }
}
