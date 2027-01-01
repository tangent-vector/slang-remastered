//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

func original(x : float) -> float
{
    return x * x;
}

[PrimalSubstituteOf(original)]
[BackwardDifferentiable]
func primalSubst(x : float) -> float
{
    return 2.0f * x * x;
}

[BackwardDifferentiable]
func caller(x : float) -> float
{
    return original(x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a = diffPair(3.0, 1.0);
    __bwd_diff(caller)(a, 1.0);
    outputBuffer[0] = a.d;                                      // Expect: 12.0
    outputBuffer[1] = __fwd_diff(caller)(diffPair(3.0, 1.0)).p; // Expect: 18.0
    outputBuffer[2] = caller(3.0); // Expect: 9.0
}
