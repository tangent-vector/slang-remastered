//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dpfloat2 = DifferentialPair<float2>;

[BackwardDifferentiable]
func diffLog2(x : float) -> float
{
    return log2(x);
}

[BackwardDifferentiable]
func diffLog2(x : float2) -> float2
{
    return log2(x);
}

[BackwardDifferentiable]
func diffExp2(x : float) -> float
{
    return exp2(x);
}

[BackwardDifferentiable]
func diffExp2(x : float2) -> float2
{
    return exp2(x);
}

[BackwardDifferentiable]
func diffLog10(x : float) -> float
{
    return log10(x);
}

[BackwardDifferentiable]
func diffLog10(x : float2) -> float2
{
    return log10(x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Test log2 derivative: d/dx(log2(x)) = 1/(x * ln(2))
    // For x=8, derivative = 1/(8 * 0.693147) = 0.180337
    // With dOut=2.0: 2.0 * 0.180337 = 0.360674
    {
        var dpa : dpfloat = dpfloat(8.0, 0.0);
        bwd_diff(diffLog2)(dpa, 2.0);
        outputBuffer[0] = dpa.d; // CHECK: 0.360674
    }

    // Test log2 with vector
    // For x=2, derivative = 1/(2 * 0.693147) = 0.721348
    // For x=4, derivative = 1/(4 * 0.693147) = 0.360674
    {
        var dpx : dpfloat2 = dpfloat2(float2(2.0, 4.0), float2(0.0, 0.0));
        bwd_diff(diffLog2)(dpx, float2(1.0, 1.0));
        outputBuffer[1] = dpx.d[0]; // CHECK: 0.721348
        outputBuffer[2] = dpx.d[1]; // CHECK: 0.360674
    }

    // Test exp2 derivative: d/dx(2^x) = 2^x * ln(2)
    // For x=3, derivative = 8 * 0.693147 = 5.545177
    // With dOut=1.5: 1.5 * 5.545177 = 8.317766
    {
        var dpa : dpfloat = dpfloat(3.0, 0.0);
        bwd_diff(diffExp2)(dpa, 1.5);
        outputBuffer[3] = dpa.d; // CHECK: 8.317766
    }

    // Test exp2 with vector
    // For x=2, derivative = 4 * 0.693147 = 2.772589
    // For x=1, derivative = 2 * 0.693147 = 1.386294
    {
        var dpx : dpfloat2 = dpfloat2(float2(2.0, 1.0), float2(0.0, 0.0));
        bwd_diff(diffExp2)(dpx, float2(1.0, 1.0));
        outputBuffer[4] = dpx.d[0]; // CHECK: 2.772589
        outputBuffer[5] = dpx.d[1]; // CHECK: 1.386294
    }

    // Test forward mode for log2
    // d/dx(log2(4)) = 1/(4 * ln(2)) = 0.360674
    {
        var dpx : dpfloat = dpfloat(4.0, 1.0);
        var result : dpfloat = fwd_diff(diffLog2)(dpx);
        outputBuffer[6] = result.d; // CHECK: 0.360674
    }

    // Test forward mode for exp2
    // d/dx(2^2) = 4 * ln(2) = 2.772589
    {
        var dpx : dpfloat = dpfloat(2.0, 1.0);
        var result : dpfloat = fwd_diff(diffExp2)(dpx);
        outputBuffer[7] = result.d; // CHECK: 2.772589
    }

    // Test log10 derivative: d/dx(log10(x)) = 1/(x * ln(10))
    // For x=100, derivative = 1/(100 * 2.302585) = 0.004343
    // With dOut=2.0: 2.0 * 0.004343 = 0.008686
    {
        var dpa : dpfloat = dpfloat(100.0, 0.0);
        bwd_diff(diffLog10)(dpa, 2.0);
        outputBuffer[8] = dpa.d; // CHECK: 0.008686
    }

    // Test log10 with vector
    // For x=10, derivative = 1/(10 * 2.302585) = 0.043429
    // For x=1000, derivative = 1/(1000 * 2.302585) = 0.000434
    {
        var dpx : dpfloat2 = dpfloat2(float2(10.0, 1000.0), float2(0.0, 0.0));
        bwd_diff(diffLog10)(dpx, float2(1.0, 1.0));
        outputBuffer[9] = dpx.d[0]; // CHECK: 0.043429
        outputBuffer[10] = dpx.d[1]; // CHECK: 0.000434
    }

    // Test forward mode for log10
    // d/dx(log10(100)) = 1/(100 * ln(10)) = 0.004343
    {
        var dpx : dpfloat = dpfloat(100.0, 1.0);
        var result : dpfloat = fwd_diff(diffLog10)(dpx);
        outputBuffer[11] = result.d; // CHECK: 0.004343
    }
}
