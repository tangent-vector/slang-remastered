//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat3 = DifferentialPair<float3>;

[BackwardDifferentiable]
func diffDot(x : float3, y : float3) -> float
{
    return dot(x, y);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpx : dpfloat3 = dpfloat3(float3(-0.5, 0.7, 0.8), float3(0.0, 0.0, 0.0));
        var dpy : dpfloat3 = dpfloat3(float3(0.0, 0.0, 1.0), float3(0.0, 0.0, 0.0));
        __bwd_diff(diffDot)(dpx, dpy, 1.0);
        outputBuffer[0] = dpx.d[0]; // Expect: 0.000000
        outputBuffer[1] = dpx.d[1]; // Expect: 0.000000
        outputBuffer[2] = dpx.d[2]; // Expect: 1.000000
        outputBuffer[3] = dpy.d[0]; // Expect: -0.500000
        outputBuffer[4] = dpy.d[1]; // Expect: 0.700000
        outputBuffer[5] = dpy.d[2]; // Expect: 0.800000
    }
}
