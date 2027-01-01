//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
func f(x : float) -> float
{
    var k : float = x > 1e-8 ? atan2(x, x) : 0.0;
    return k;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = diffPair(2.0);

        __bwd_diff(f)(dpa, 1.0);

        outputBuffer[0] = dpa.d; // Expect: 0.0
    }

    {
        var dpa : dpfloat = diffPair(0.0,);

        __bwd_diff(f)(dpa, 1.0);

        outputBuffer[1] = dpa.d; // Expect: 0.0, but if select is not turned into if-else,
                                 // this will be 'inf' or 'nan'
    }
}
