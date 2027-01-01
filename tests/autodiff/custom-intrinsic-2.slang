//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;

func f(x : float) -> float
{
    return x*x;
}

[ForwardDerivativeOf(f)]
func df(x : DifferentialPair<float>) -> DifferentialPair<float>
{
    var primal = x.p * x.p;
    var diff = 2 * x.p * x.d;
    return DifferentialPair<float>(primal, diff);
}

[ForwardDifferentiable]
func g(x : float) -> float
{
    return f(x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(3.0, 1.0);

        outputBuffer[0] = f(dpa.p);        // Expect: 9.0
        outputBuffer[1] = __fwd_diff(g)(dpa).d; // Expect: 6.0
    }
}
