//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
func test_simple_nested_loop(y : float) -> float
{
    var t : float = y;

    for (var i : int = 0; i < 2; i++)
    {
        for (var j : int = 0; j < 2; j++)
        {
            t = t * float((i + j + 1));
        }
    }

    return t;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_simple_nested_loop)(dpa, 1.0f);
        outputBuffer[0] = dpa.d; // Expect: 12.0 * 1
    }

    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_simple_nested_loop)(dpa, 0.4f);
        outputBuffer[1] = dpa.d; // Expect: 12 * 0.4 = 4.8
    }
}
