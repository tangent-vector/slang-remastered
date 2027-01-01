//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
func test_single_branch(y : float) -> float
{
    var o : float;
    if (y > 0.5)
    {
        o = y * 2.0f;
    }
    else
    {
        o = y + 1.0f;
    }

    return o;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_single_branch)(dpa, 1.0f);
        outputBuffer[0] = dpa.d; // Expect: 2.0
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_single_branch)(dpa, 1.0f);
        outputBuffer[1] = dpa.d; // Expect: 1.0
    }
}

//CHK: note: no checkpoint contexts to report