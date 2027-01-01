//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[Differentiable]
func mySqr_fwd(x : DifferentialPair<float>) -> DifferentialPair<float>
{
    return DifferentialPair<float>(x.p * x.p, 3.0 * x.p * x.d);
}

[ForwardDerivative(mySqr_fwd)]
func mySqr(x : float) -> float
{
    return x * x;
}

[ForwardDifferentiable]
func f(x : float) -> float
{
    return mySqr(x * x);
}

[ForwardDifferentiable]
func df(x : float) -> float
{
    return fwd_diff(f)(DifferentialPair<float>(x, 1.0)).d;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Given f(x) = (x^2) * (x^2), and
    // f'(x) = (3x * x^2) + (x^2 * 3x)
    // Note: intentionally wrong to catch errors where the custom derivative is not used
    //
    // f''(x) = 2 * ((6x^2) + (3x^2))
    // f''(x) = 18 * x^2
    //
    // Expect f''(4) = 288
    //
    outputBuffer[0] = fwd_diff(df)(DifferentialPair<float>(4.0, 1.0)).d; // CHECK: 288
}
