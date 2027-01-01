//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;

[BackwardDifferentiable]
func diffAsinh(x : float) -> float
{
    return asinh(x);
}

[BackwardDifferentiable]
func diffAcosh(x : float) -> float
{
    return acosh(x);
}

[BackwardDifferentiable]
func diffAtanh(x : float) -> float
{
    return atanh(x);
}

[numthreads(1, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var index = 0U;

    let sinhValue = 2;
    {
        // Expected: 1 / sqrt(x^2 + 1) = 1 / sqrt(4 + 1) = 0.447214
        // CHECK: 0.447214
        var dpx : dpfloat = dpfloat(sinhValue, 1.0);
        var res : dpfloat = __fwd_diff(diffAsinh)(dpx);
        outputBuffer[index++] = res.d;
    }
    {
        // Check backward mode agrees with forward
        // CHECK: 0.447214
        var dpx : dpfloat = diffPair(sinhValue);
        __bwd_diff(diffAsinh)(dpx, 1.0);
        outputBuffer[index++] = dpx.d;
    }

    let coshValue = 4;
    {
        // Expected: 1 / sqrt(x^2 + 1) = 1 / sqrt(16 - 1) = 0.258199
        // CHECK: 0.258199
        var dpx : dpfloat = dpfloat(coshValue, 1.0);
        var res : dpfloat = __fwd_diff(diffAcosh)(dpx);
        outputBuffer[index++] = res.d;
    }
    {
        // Check backward mode agrees with forward
        // CHECK: 0.258199
        var dpx : dpfloat = diffPair(coshValue);
        __bwd_diff(diffAcosh)(dpx, 1.0);
        outputBuffer[index++] = dpx.d;
    }


    let tanhValue = 0.5;
    {
        // Expected: 1 / (1 - x^2) = 1 / (1 - 0.25) = 1.333...
        // CHECK: 1.3333
        var dpx : dpfloat = dpfloat(tanhValue, 1.0);
        var res : dpfloat = __fwd_diff(diffAtanh)(dpx);
        outputBuffer[index++] = res.d;
    }
    {
        // Check backward mode agrees with forward
        // CHECK: 1.3333
        var dpx : dpfloat = diffPair(tanhValue);
        __bwd_diff(diffAtanh)(dpx, 1.0);
        outputBuffer[index++] = dpx.d;
    }
}


