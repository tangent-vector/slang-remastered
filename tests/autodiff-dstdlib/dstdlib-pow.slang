//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dpfloat2 = DifferentialPair<float2>;
typealias dpfloat3 = DifferentialPair<float3>;

[BackwardDifferentiable]
func diffPow(x : float, y : float) -> float
{
    return pow(x, y);
}

[BackwardDifferentiable]
func diffPow(x : float2, y : float2) -> float2
{
    return pow(x, y);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpx : dpfloat = dpfloat(5.0, 1.0);
        var dpy : dpfloat = dpfloat(3.0, 0.0);
        var res : dpfloat = __fwd_diff(diffPow)(dpx, dpy);
        outputBuffer[0] = res.p;               // Expect: 125.000000
        outputBuffer[1] = res.d;               // Expect: 75.000000
    }

    {
        var dpx : dpfloat2 = dpfloat2(float2(10.0, 3.0), float2(0.0, -2.0));
        var dpy : dpfloat2 = dpfloat2(float2(2.5, 4.0), float2(1.0, 1.0));
        var res : dpfloat2 = __fwd_diff(diffPow)(dpx, dpy);
        outputBuffer[2] = res.p[0];            // Expect: 316.227722
        outputBuffer[3] = res.d[0];            // Expect: 728.141235
        outputBuffer[4] = res.p[1];            // Expect: 81.000000
        outputBuffer[5] = res.d[1];            // Expect: -127.012398
    }

    {
        var dpx : dpfloat2 = dpfloat2(float2(2.0, 4.0), float2(0.0, 0.0));
        var dpy : dpfloat2 = dpfloat2(float2(3.0, -2.0), float2(0.0, 0.0));
        __bwd_diff(diffPow)(dpx, dpy, float2(1.0, 1.0));
        outputBuffer[6] = dpx.d[0]; // Expect: 12.000000
        outputBuffer[7] = dpx.d[1]; // Expect: -0.031250
        outputBuffer[8] = dpy.d[0]; // Expect: 5.545177
        outputBuffer[9] = dpy.d[1]; // Expect: 0.086643
    }
}
