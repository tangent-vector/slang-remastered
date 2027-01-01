//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dpfloat2 = DifferentialPair<float2>;

[BackwardDifferentiable]
func diffCopysign(x : float, y : float) -> float
{
    return copysign(x, y);
}

[BackwardDifferentiable]
func diffCopysign(x : float2, y : float2) -> float2
{
    return copysign(x, y);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Test 1: forward diff copysign(3.0, -1.0) with dx=2.0, dy=1.0
    {
        var dpx : dpfloat = dpfloat(3.0, 2.0);
        var dpy : dpfloat = dpfloat(-1.0, 1.0);
        var res : dpfloat = __fwd_diff(diffCopysign)(dpx, dpy);
        outputBuffer[0] = res.p;
        outputBuffer[1] = res.d;
    }

    // Test 2: forward diff copysign(-2.0, 4.0) with dx=1.5, dy=-0.5
    {
        var dpx : dpfloat = dpfloat(-2.0, 1.5);
        var dpy : dpfloat = dpfloat(4.0, -0.5);
        var res : dpfloat = __fwd_diff(diffCopysign)(dpx, dpy);
        outputBuffer[2] = res.p;
        outputBuffer[3] = res.d;
    }

    // Test 3: forward diff copysign(0.0, -1.0) with dx=3.0, dy=2.0
    {
        var dpx : dpfloat = dpfloat(0.0, 3.0);
        var dpy : dpfloat = dpfloat(-1.0, 2.0);
        var res : dpfloat = __fwd_diff(diffCopysign)(dpx, dpy);
        outputBuffer[4] = res.p;
        outputBuffer[5] = res.d;
    }

    // Test 4: vector forward diff
    {
        var dpx : dpfloat2 = dpfloat2(float2(5.0, -3.0), float2(1.0, 2.0));
        var dpy : dpfloat2 = dpfloat2(float2(-2.0, 4.0), float2(0.5, -1.0));
        var res : dpfloat2 = __fwd_diff(diffCopysign)(dpx, dpy);
        outputBuffer[6] = res.p[0];
        outputBuffer[7] = res.d[0];
        outputBuffer[8] = res.p[1];
        outputBuffer[9] = res.d[1];
    }

    // Test 5: backward diff copysign(4.0, -2.0)
    {
        var dpx : dpfloat = dpfloat(4.0, 0.0);
        var dpy : dpfloat = dpfloat(-2.0, 0.0);
        __bwd_diff(diffCopysign)(dpx, dpy, 1.0);
        outputBuffer[10] = dpx.d;
        outputBuffer[11] = dpy.d;
    }

    // Test 6: backward diff copysign(-3.0, 5.0)
    {
        var dpx : dpfloat = dpfloat(-3.0, 0.0);
        var dpy : dpfloat = dpfloat(5.0, 0.0);
        __bwd_diff(diffCopysign)(dpx, dpy, 2.0);
        outputBuffer[12] = dpx.d;
        outputBuffer[13] = dpy.d;
    }

    // Test 7: copysign with y=0 - derivative should be 0
    {
        var dpx : dpfloat = dpfloat(3.0, 2.0);
        var dpy : dpfloat = dpfloat(0.0, 1.0);
        var res : dpfloat = __fwd_diff(diffCopysign)(dpx, dpy);
        outputBuffer[14] = res.p;
        outputBuffer[15] = res.d;
    }

    // Test 8: copysign with x=0 - derivative should be 0
    {
        var dpx : dpfloat = dpfloat(0.0, 2.0);
        var dpy : dpfloat = dpfloat(-1.0, 1.0);
        var res : dpfloat = __fwd_diff(diffCopysign)(dpx, dpy);
        outputBuffer[16] = res.p;
        outputBuffer[17] = res.d;
    }

    // Test 9: vector backward diff
    {
        var dpx : dpfloat2 = dpfloat2(float2(2.0, -1.0), float2(0.0, 0.0));
        var dpy : dpfloat2 = dpfloat2(float2(-3.0, 4.0), float2(0.0, 0.0));
        __bwd_diff(diffCopysign)(dpx, dpy, float2(1.0, 3.0));
        outputBuffer[18] = dpx.d[0];
        outputBuffer[19] = dpx.d[1];
    }
}