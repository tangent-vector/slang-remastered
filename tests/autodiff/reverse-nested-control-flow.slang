//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
func test_if_only(y : float) -> float
{
    var o : float = y + 1.0f;
    if (y > 0.5)
    {
        o = y * 2.0f;
    }

    return o;
}

[BackwardDifferentiable]
func test_nested_ifelse(y : float) -> float
{
    var o : float = 0.0f;
    if (y > 0.5)
    {
        o = y * 2.0f;
    }
    else
    {
        if (y > 0.25)
        {
            o = y * 3.0f + 2.0f;
        }
        else
        {
            o = y * 4.0f;
        }
    }

    return o;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_nested_ifelse)(dpa, 1.0f);
        outputBuffer[0] = dpa.d; // Expect: 2.0
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_nested_ifelse)(dpa, 1.0f);
        outputBuffer[1] = dpa.d; // Expect: 3.0
    }

    {
        var dpa : dpfloat = dpfloat(0.2, 0.0);

        __bwd_diff(test_nested_ifelse)(dpa, 1.0f);
        outputBuffer[2] = dpa.d; // Expect: 4.0
    }

    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_if_only)(dpa, 1.0f);
        outputBuffer[3] = dpa.d; // Expect: 2.0
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_if_only)(dpa, 1.0f);
        outputBuffer[4] = dpa.d; // Expect: 1.0
    }
}
