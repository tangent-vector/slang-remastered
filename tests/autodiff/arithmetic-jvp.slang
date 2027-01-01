//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[ForwardDifferentiable]
func f(x : float) -> float
{
    return x;
}

func g_jvp_(dpx : dpfloat) -> dpfloat
{
    return dpfloat(dpx.p, 2 * dpx.d);
}

[ForwardDerivative(g_jvp_)]
func g(x : float) -> float
{
    return x + x;
}

[ForwardDifferentiable]
func h(x : float, y : float) -> float
{
    var m : float = x + y;
    var n : float = x - y;
    return m * n + 2 * x * y;
}

[ForwardDifferentiable]
func j(x : float, y : float) -> float
{
    var m : float = x / y;
    return m * y;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(2.0, 1.0);
        var dpb : dpfloat = dpfloat(1.5, 1.0);

        outputBuffer[0] = __fwd_diff(f)(dpa).d;                   // Expect: 1
        outputBuffer[1] = __fwd_diff(f)(dpfloat(dpa.p, 0.0)).d; // Expect: 0
        outputBuffer[2] = __fwd_diff(g)(dpa).d;                   // Expect: 2
        outputBuffer[3] = __fwd_diff(h)(dpa, dpb).d;              // Expect: 8
        outputBuffer[4] = __fwd_diff(j)(dpa, dpb).d;               // Expect: 1
    }
}
