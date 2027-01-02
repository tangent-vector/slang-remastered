//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

func rng(state : int, x : float) -> float
{
    return float(state) + x;
}

[BackwardDerivativeOf(rng)]
func rng_bwd(inState : int, x : inout DifferentialPair<float>, dOut : float)
{
    x = diffPair(x.p, float(inState) + dOut - 1.0);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var x = diffPair(2.0, 1.0);

    __bwd_diff(rng)(4, x, 3.0);

    outputBuffer[0] = x.d; // should be 6

}
