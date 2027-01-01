//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dpfloat3 = DifferentialPair<float3>;

[ForwardDifferentiable]
func f(a : float) -> float
{
    return a * a + a;
}

[ForwardDifferentiable]
func f(a : float3) -> float
{
    return a.x * a.y + a.z;
}

[ForwardDifferentiable]
func g(a : float) -> float
{
    // df((2.0, 4.0, 6.0), (1.0, 2.0, 3.0))
    // 2.0 * 2.0 + 4.0 * 1.0 + 3.0 = 11.0
    return f(float3(a, 2*a, 3*a));
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(2.0, 1.0);
        var dpf3 : dpfloat3 = dpfloat3(float3(1.0, 3.0, 5.0), float3(0.5, 1.5, 2.5));

        outputBuffer[0] = f(dpa.p);                               // Expect: 6
        outputBuffer[1] = f(dpf3.p);                              // Expect: 8
        outputBuffer[2] = __fwd_diff(f)(dpf3).d;                       // Expect: 5.5
        outputBuffer[3] = __fwd_diff(f)(dpa).d;                        // Expect: 5
        outputBuffer[4] = __fwd_diff(g)(dpa).d;                        // Expect: 11.0
    }
}
