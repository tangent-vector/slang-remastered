//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dpfloat2 = DifferentialPair<float2>;

[BackwardDifferentiable]
func diffLog(x : float) -> float
{
    return log(x);
}

[BackwardDifferentiable]
func diffLog(x : float2) -> float2
{
    return log(x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(10.0, 0.0);
        __bwd_diff(diffLog)(dpa, 3.0);
        outputBuffer[0] = dpa.d; // Expect: 0.300000
    }

    {
        var dpx : dpfloat2 = dpfloat2(float2(2.0, 5.0), float2(0.0, 0.0));
        __bwd_diff(diffLog)(dpx, float2(1.0, 1.0));
        outputBuffer[1] = dpx.d[0]; // Expect: 0.500000
        outputBuffer[2] = dpx.d[1]; // Expect: 0.200000
    }
}
