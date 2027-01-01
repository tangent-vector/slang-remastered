//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat3 = DifferentialPair<float3>;
typealias dfloat3 = float3.Differential;

typealias dpfloat2 = DifferentialPair<float2>;
typealias dfloat2 = float2.Differential;

[BackwardDifferentiable]
func test_simple(x : float3, y : float3) -> float3
{
    return x + y;
}

[BackwardDifferentiable]
func test_swizzles(x : float3, y : float3) -> float
{
    return x.y + y.x;
}

[BackwardDifferentiable]
func test_constructor(x : float3, y : float3) -> float3
{
    return float3(x.y + y.x, y.z, x.z);
}

[BackwardDifferentiable]
func test_complex_arith(x : float3, y : float2) -> float3
{
    var t : float2 = float2(x.x, y.x) + 2.0 * float2(x.z, y.y);
    return float3(
        (2.0f * x.z + y.y * 4.0f - t.y),
        (3.0f * t + y).x,
        t.x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpx : dpfloat3 = dpfloat3(float3(2.0, 3.0, 4.0), float3(0.0, 0.0, 0.0));
        var dpy : dpfloat3 = dpfloat3(float3(1.5, 2.5, 3.5), float3(0.0, 0.0, 0.0));

        __bwd_diff(test_simple)(dpx, dpy, dfloat3(1.0, 2.0, 3.0));
        outputBuffer[0] = dpx.d.y; // Expect: 2
        outputBuffer[1] = dpy.d.y; // Expect: 2
    }

    {
        var dpx : dpfloat3 = dpfloat3(float3(2.0, 3.0, 4.0), float3(0.0, 0.0, 0.0));
        var dpy : dpfloat3 = dpfloat3(float3(1.5, 2.5, 3.5), float3(0.0, 0.0, 0.0));

        __bwd_diff(test_swizzles)(dpx, dpy, 2.3);
        outputBuffer[2] = dpx.d.y; // Expect: 2.3
        outputBuffer[3] = dpy.d.x; // Expect: 2.3
        outputBuffer[4] = dpy.d.y; // Expect: 0.0
    }

    {
        var dpx : dpfloat3 = dpfloat3(float3(2.0, 3.0, 4.0), float3(0.0, 0.0, 0.0));
        var dpy : dpfloat3 = dpfloat3(float3(1.5, 2.5, 3.5), float3(0.0, 0.0, 0.0));

        __bwd_diff(test_constructor)(dpx, dpy, float3(1.0, 1.5, 2.0));
        outputBuffer[5] = dpx.d.y; // Expect: 1.0
        outputBuffer[6] = dpy.d.x; // Expect: 1.0
        outputBuffer[7] = dpy.d.z; // Expect: 1.5
    }

    {
        var dpx : dpfloat3 = dpfloat3(float3(2.0, 3.0, 4.0), float3(0.0, 0.0, 0.0));
        var dpy : dpfloat2 = dpfloat2(float2(1.5, 2.5), float2(0.0, 0.0));

        __bwd_diff(test_complex_arith)(dpx, dpy, float3(1.0, 1.5, 2.0));
        outputBuffer[8] = dpx.d.y; // Expect: 0.0
        outputBuffer[9] = dpy.d.x; // Expect: -1.0 + 1.5 = 0.5
        outputBuffer[10] = dpx.d.z; // Expect: 2.0 + 9.0 + 4.0 = 15.0
    }

}
