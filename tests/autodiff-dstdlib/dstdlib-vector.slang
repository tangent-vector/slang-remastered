//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;

[ForwardDifferentiable]
func f(x : float) -> float
{
    var vx : float3 = float3(x, 2*x, 3*x);
    var vexpx : float3 = exp(vx);
    return vexpx.x + vexpx.y + vexpx.z;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(2.0, 1.0);

        outputBuffer[0] = f(dpa.p);        // Expect: 465.415999
        outputBuffer[1] = __fwd_diff(f)(dpa).d; // Expect: 1326.871736
    }
}