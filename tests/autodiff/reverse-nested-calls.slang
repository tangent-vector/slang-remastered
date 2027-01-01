//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
func g(y : float) -> float
{
    var result : float = 2.0f * y;
    return result * result;
}

[BackwardDifferentiable]
func f(x : float) -> float
{
    return 3.0f * g(2.0f * x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var dpa : dpfloat = dpfloat(1.0, 0.0);

    __bwd_diff(f)(dpa, 1.0f);
    outputBuffer[0] = dpa.d; // Expect: 96.0
}

//CHK-NOT: note