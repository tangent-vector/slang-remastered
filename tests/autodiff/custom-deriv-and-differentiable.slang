//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[ForwardDerivative(diff_f)]
[Differentiable]
func f(v : float) -> float
{
    return v * v;
}

func diff_f(v : DifferentialPair<float>) -> DifferentialPair<float>
{
    return diffPair(v.p * v.p, 3 * v.d * v.p); // Wrong on purpose
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var p = diffPair(3.0, 1.0);
    let rs = fwd_diff(f)(p); // The compiler should prefer the custom derivative over the auto-generated one
                             // even though "f" has both.
    outputBuffer[0] = rs.d; // CHECK: 9.0
}
