//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat3 = DifferentialPair<float3>;
typealias dfloat3 = float3.Differential;

typealias dpfloat2 = DifferentialPair<float2>;
typealias dfloat2 = float2.Differential;

[BackwardDifferentiable]
func test_reshape(x : float3, y : float3, i : int, j : int) -> float2
{
    var m : float2x3 = float2x3(x, y);
    let mSmall = float2x2(m);
    return mSmall[i] + mSmall[j];
}

[BackwardDifferentiable]
func test_vectorFromScalar(x : float) -> float3
{
    return float3(x);
}

[BackwardDifferentiable]
func test_matrixFromScalar(x : float) -> float3x3
{
    return float3x3(x);
}

[BackwardDifferentiable]
func test_matrixConstruct(a : float, b : float, c : float, d : float) -> float2x2
{
    return float2x2(a, b, c, d);
}

[BackwardDifferentiable]
func test_makeVector(x : float, y : float2) -> float3
{
    return float3(x, y);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpx : dpfloat3 = dpfloat3(float3(2.0, 3.0, 4.0), float3(0.0, 0.0, 0.0));
        var dpy : dpfloat3 = dpfloat3(float3(1.5, 2.5, 3.5), float3(0.0, 0.0, 0.0));

        __bwd_diff(test_reshape)(dpx, dpy, 0, 1, dfloat2(1.0, 2.0));
        outputBuffer[0] = dpx.d.y; // Expect: 2
        outputBuffer[1] = dpy.d.y; // Expect: 2
    }

    {
        var dpx : DifferentialPair<float> = diffPair(1.0, 0.0);

        __bwd_diff(test_vectorFromScalar)(dpx, dfloat3(2.0));
        outputBuffer[2] = dpx.d; // Expect: 6.0
    }

    {
        var dpx : DifferentialPair<float> = diffPair(1.0, 0.0);

        __bwd_diff(test_matrixFromScalar)(dpx, float3x3(1.0));
        outputBuffer[3] = dpx.d; // Expect: 9.0
    }
    {
        var dpa : DifferentialPair<float> = diffPair(1.0, 0.0);
        var dpb : DifferentialPair<float> = diffPair(1.0, 0.0);
        var dpc : DifferentialPair<float> = diffPair(1.0, 0.0);
        var dpd : DifferentialPair<float> = diffPair(1.0, 0.0);

        __bwd_diff(test_matrixConstruct)(dpa, dpb, dpc, dpd, float2x2(1.0, 2.0, 3.0, 4.0));
        outputBuffer[4] = dpa.d; // Expect: 1.0
        outputBuffer[5] = dpb.d; // Expect: 2.0
        outputBuffer[6] = dpc.d; // Expect: 3.0
        outputBuffer[7] = dpd.d; // Expect: 4.0
    }
    {
        var dpx : DifferentialPair<float> = diffPair(1.0, 0.0);
        var dpy : dpfloat2 = dpfloat2(float2(1.5, 2.5), float2(0.0, 0.0));

        __bwd_diff(test_makeVector)(dpx, dpy, float3(1.0, 1.5, 2.0));
        outputBuffer[8] = dpx.d; // Expect: 1.0
        outputBuffer[9] = dpy.d.x; // Expect: 1.5
        outputBuffer[10] = dpy.d.y; // Expect: 2.0
    }

}
