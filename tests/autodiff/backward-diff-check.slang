//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
func test() -> float
{
    return 2.0f;
}

func noDiffFunc(x : float) -> float { return x; }

[BackwardDerivativeOf(test)]
func d_test(dOut : float)
{
    outputBuffer[0] = noDiffFunc(dOut);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    __bwd_diff(test)(3.0f);
}
