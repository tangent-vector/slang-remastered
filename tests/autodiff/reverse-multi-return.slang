//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
func test_multi_return(y : float) -> float
{
    if (y > 0.6)
    {
        if (y > 0.8)
        {
            return y * 10.0f;
        }
        else
        {
            return y * 4.0f;
        }
    }
    return y * 6.0f;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_multi_return)(dpa, 1.0f);
        outputBuffer[0] = dpa.d; // Expect: 10.0
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_multi_return)(dpa, 1.0f);
        outputBuffer[1] = dpa.d; // Expect: 6.0
    }

    {
        var dpa : dpfloat = dpfloat(0.7, 0.0);

        __bwd_diff(test_multi_return)(dpa, 1.0f);
        outputBuffer[2] = dpa.d; // Expect: 4.0
    }
}
