//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
func test_simple_single_iter_loop(y : float) -> float
{
    var x : float = 0;

    for (var i : int = 0; i < 1; i++)
    {
        if (y > 0.6)
        {
            x = y * 10.0f;
            break;
        }
        else
        {
            x = y * 6.0f;
            break;
        }
    }

    return x;
}

[BackwardDifferentiable]
func test_nested_if_else_single_iter_loop(y : float) -> float
{
    var x : float = 0;

    for (var i : int = 0; i < 1; i++)
    {
        if (y > 0.6)
        {
            if (y > 0.8)
            {
                x = y * 10.0f;
                break;
            }
            else
            {
                x = y * 4.0f;
                break;
            }
        }

        x = y * 6.0f;
        break;
    }

    return x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_simple_single_iter_loop)(dpa, 1.0f);
        outputBuffer[0] = dpa.d; // Expect: 10.0
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_simple_single_iter_loop)(dpa, 1.0f);
        outputBuffer[1] = dpa.d; // Expect: 6.0
    }

    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_nested_if_else_single_iter_loop)(dpa, 1.0f);
        outputBuffer[2] = dpa.d; // Expect: 10.0
    }

    {
        var dpa : dpfloat = dpfloat(0.7, 0.0);

        __bwd_diff(test_nested_if_else_single_iter_loop)(dpa, 1.0f);
        outputBuffer[3] = dpa.d; // Expect: 4.0
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_nested_if_else_single_iter_loop)(dpa, 1.0f);
        outputBuffer[4] = dpa.d; // Expect: 6.0
    }
}
