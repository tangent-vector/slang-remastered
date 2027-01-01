//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
func f(x : float, y : float) -> float
{
    return x > 0.0 ? sqrt(x)*sqrt(x) : y;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(2.0, 1.0);
        var dpb : dpfloat = dpfloat(0.5, 1.0);

        __bwd_diff(f)(dpa, dpb, 1.0);

        outputBuffer[0] = dpa.d;    // Expect: 1.0
        outputBuffer[1] = dpb.d;    // Expect: 0.0
    }

    {
        var dpa : dpfloat = dpfloat(-0.3, 1.0);
        var dpb : dpfloat = dpfloat(0.3, 1.0);

        __bwd_diff(f)(dpa, dpb, 1.0);

        outputBuffer[2] = dpa.d; // Expect: 0.0
        outputBuffer[3] = dpb.d; // Expect: 1.0
    }
}
