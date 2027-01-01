//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dpfloat2 = DifferentialPair<float2>;
typealias dpfloat3 = DifferentialPair<float3>;

[BackwardDifferentiable]
func diffAbs(x : float) -> float
{
    return abs(x);
}

[BackwardDifferentiable]
func diffAbs(x : float3) -> float3
{
    return abs(x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpx : dpfloat = dpfloat(-3.0, 2.0);
        var res : dpfloat = __fwd_diff(diffAbs)(dpx);
        outputBuffer[0] = res.p;               // Expect: 3.000000
        outputBuffer[1] = res.d;               // Expect: -2.000000
    }

    {
        var dpx : dpfloat3 = dpfloat3(float3(2.0f, -3.0f, -1.0f), float3(-2.0f, 3.0f, -1.0f));
        var res : dpfloat3 = __fwd_diff(diffAbs)(dpx);
        outputBuffer[2] = res.p[0];            // Expect: 2.000000
        outputBuffer[3] = res.d[0];            // Expect: -2.000000
        outputBuffer[4] = res.p[1];            // Expect: 3.000000
        outputBuffer[5] = res.d[1];            // Expect: -3.000000
        outputBuffer[6] = res.p[2];            // Expect: 1.000000
        outputBuffer[7] = res.d[2];            // Expect: 1.000000
    }

    {
        var dpx : dpfloat = dpfloat(-3.0, 0.0);
        __bwd_diff(diffAbs)(dpx, 2.0);
        outputBuffer[8] = dpx.d; // Expect: -2.000000
    }

    {
        var dpx : dpfloat3 = dpfloat3(float3(2.0f, -3.0f, -1.0f), float3(0.0f, 0.0f, 0.0f));
        __bwd_diff(diffAbs)(dpx, float3(1.0f, 1.0f, 1.0f));
        outputBuffer[9] = dpx.d[0];  // Expect: 1.000000
        outputBuffer[10] = dpx.d[1]; // Expect: -1.000000
        outputBuffer[11] = dpx.d[2]; // Expect: -1.000000
    }
}
