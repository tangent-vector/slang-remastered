//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dpfloat2 = DifferentialPair<float2>;
typealias dpfloat3 = DifferentialPair<float3>;

[BackwardDifferentiable]
func diffExp(x : float) -> float
{
    return exp(x);
}

[BackwardDifferentiable]
func diffSin(x : float) -> float
{
    return sin(x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpx : dpfloat = dpfloat(2.0, 1.0);
        __bwd_diff(diffExp)(dpx, 1.0);
        outputBuffer[0] = dpx.p; // Expect: 2
        outputBuffer[1] = dpx.d; // Expect: 7.389056
    }

    {
        var dpx : dpfloat = dpfloat(0.0, 1.0);
        __bwd_diff(diffExp)(dpx, 1.0);
        outputBuffer[2] = dpx.p; // Expect: 0.000000
        outputBuffer[3] = dpx.d; // Expect: 1.000000
    }

    {
        var dpx : dpfloat = dpfloat(float.getPi(), 1.0);
        __bwd_diff(diffSin)(dpx, 1.0);
        outputBuffer[4] = dpx.d; // Expect: -1.000000
    }

    {
        var dpx : dpfloat = dpfloat(float.getPi() / 3.0, 1.0);
        __bwd_diff(sincos)(dpx, 1.0, 0.0);
        outputBuffer[5] = dpx.d; // Expect: 0.5
        __bwd_diff(sincos)(dpx, 0.0, 1.0);
        outputBuffer[6] = dpx.d; // Expect: -0.8660254
        __bwd_diff(sincos)(dpx, 1.0, 1.0);
        outputBuffer[7] = dpx.d; // Expect: -0.3660254
    }
}
