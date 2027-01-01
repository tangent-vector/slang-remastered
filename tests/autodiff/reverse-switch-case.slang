//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
func test_simple_switch(y : float, i : int) -> float
{
    var o : float;
    switch (i)
    {
        case 0:
        case 1:
            o = y * 2.0;
            break;

        case 2:
            o = y * 3.0;
            break;

        default:
            o = y;
    }

    return o;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_simple_switch)(dpa, 1, 1.0f);
        outputBuffer[0] = dpa.d; // Expect: 2.0
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_simple_switch)(dpa, 2, 1.0f);
        outputBuffer[1] = dpa.d; // Expect: 3.0
    }

    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_simple_switch)(dpa, 3, 1.0f);
        outputBuffer[2] = dpa.d; // Expect: 1.0
    }
}
