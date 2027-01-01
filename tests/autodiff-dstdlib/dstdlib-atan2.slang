//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dpfloat2 = DifferentialPair<float2>;
typealias dpfloat3 = DifferentialPair<float3>;

[BackwardDifferentiable]
func diffAtan2(x : float, y : float) -> float
{
    return atan2(x, y);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var eps : float = 1e-4;
    {
        var dpx : dpfloat = dpfloat(5.0, 1.0);
        var dpy : dpfloat = dpfloat(3.0, 0.0);
        var res : dpfloat = __fwd_diff(diffAtan2)(dpx, dpy);
        outputBuffer[0] = res.d;
    }

    {
        var dpx : dpfloat = dpfloat(5.0, 0.0);
        var dpy : dpfloat = dpfloat(3.0, 1.0);
        var res : dpfloat = __fwd_diff(diffAtan2)(dpx, dpy);
        outputBuffer[1] = res.d;
    }

    // Test the other 3 quadrants
    {
        var dpx : dpfloat = dpfloat(-5.0, 1.0);
        var dpy : dpfloat = dpfloat(3.0, 0.0);
        var res : dpfloat = __fwd_diff(diffAtan2)(dpx, dpy);
        outputBuffer[2] = res.d;
    }

    {
        var dpx : dpfloat = dpfloat(-5.0, 0.0);
        var dpy : dpfloat = dpfloat(3.0, 1.0);
        var res : dpfloat = __fwd_diff(diffAtan2)(dpx, dpy);
        outputBuffer[3] = res.d;
    }

    {
        var dpx : dpfloat = dpfloat(-5.0, 1.0);
        var dpy : dpfloat = dpfloat(-3.0, 0.0);
        var res : dpfloat = __fwd_diff(diffAtan2)(dpx, dpy);
        outputBuffer[4] = res.d;
    }

    {
        var dpx : dpfloat = dpfloat(-5.0, 0.0);
        var dpy : dpfloat = dpfloat(-3.0, 1.0);
        var res : dpfloat = __fwd_diff(diffAtan2)(dpx, dpy);
        outputBuffer[5] = res.d;
    }

    {
        var dpx : dpfloat = dpfloat(5.0, 1.0);
        var dpy : dpfloat = dpfloat(-3.0, 0.0);
        var res : dpfloat = __fwd_diff(diffAtan2)(dpx, dpy);
        outputBuffer[6] = res.d;
    }

    {
        var dpx : dpfloat = dpfloat(5.0, 0.0);
        var dpy : dpfloat = dpfloat(-3.0, 1.0);
        var res : dpfloat = __fwd_diff(diffAtan2)(dpx, dpy);
        outputBuffer[7] = res.d;
    }

    {
        var dpx : dpfloat = diffPair(5.0);
        var dpy : dpfloat = diffPair(3.0);
        __bwd_diff(diffAtan2)(dpx, dpy, 1.0);
        outputBuffer[8] = dpx.d; // Should be equal to outputBuffer[0]
        outputBuffer[9] = dpy.d; // Should be equal to outputBuffer[2]
    }
}
