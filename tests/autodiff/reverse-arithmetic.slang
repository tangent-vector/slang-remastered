//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
func f(x : float) -> float
{
    return x;
}

[BackwardDifferentiable]
func h(x : float, y : float) -> float
{
    var m : float = x + y;
    var n : float = x - y;
    return m * n + 2 * x * y;
}

[BackwardDifferentiable]
func j(x : float, y : float) -> float
{
    var m : float = x / y;
    return m * y;
}

[BackwardDifferentiable]
func k(x : float, y : float) -> float
{
    var m : float = -x;
    return m * y;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(2.0, 1.0);

        __bwd_diff(f)(dpa, 1.0);

        outputBuffer[0] = dpa.d; // Expect: 1
    }

    {
        var dpa : dpfloat = dpfloat(2.0, 1.0);
        var dpb : dpfloat = dpfloat(1.5, 1.0);

        __bwd_diff(h)(dpa, dpb, 1.0);

        outputBuffer[1] = dpa.d; // Expect: (2 * 2.0) + (2 * 1.5) = 7.0
        outputBuffer[2] = dpb.d; // Expect: -(2 * 1.5) + (2 * 2.0) = 1.0
    }

    {
        var dpa : dpfloat = dpfloat(2.0, 1.0);
        var dpb : dpfloat = dpfloat(1.5, 1.0);

        __bwd_diff(j)(dpa, dpb, 1.0);

        outputBuffer[3] = dpa.d; // Expect: 1
        outputBuffer[4] = dpb.d; // Expect: 0
    }

    {
        var dpa : dpfloat = dpfloat(2.0, 1.0);
        var dpb : dpfloat = dpfloat(1.5, 1.0);

        __bwd_diff(k)(dpa, dpb, 1.0);

        outputBuffer[5] = dpa.d; // Expect: -1.5
        outputBuffer[6] = dpb.d; // Expect: -2.0
    }
}
