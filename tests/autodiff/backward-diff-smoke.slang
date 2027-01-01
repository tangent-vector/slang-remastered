//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
func test(x : float, y : float) -> float
{
    return 2.0f * x + y * 4.0f - x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var dpa : dpfloat = dpfloat(2.0, 0.0);
    var dpb : dpfloat = dpfloat(1.5, 0.0);

    __bwd_diff(test)(dpa, dpb, 1.0f);
    outputBuffer[0] = dpa.d; // Expect: 1
    outputBuffer[1] = dpb.d; // Expect: 4
}
