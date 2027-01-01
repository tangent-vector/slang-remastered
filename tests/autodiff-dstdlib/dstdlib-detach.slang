//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dpfloat2 = DifferentialPair<float2>;
typealias dpfloat3 = DifferentialPair<float3>;

[BackwardDifferentiable]
func diffDetach(x : float) -> float
{
    return detach(x);
}

[BackwardDifferentiable]
func diffDetach(x : float2) -> float2
{
    return detach(x);
}

[BackwardDifferentiable]
func diffDetach(x : float3) -> float3
{
    return detach(x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpx : dpfloat = dpfloat(-5.0, 1.0);
        var res : dpfloat = __fwd_diff(diffDetach)(dpx);
        outputBuffer[0] = res.p;               // Expect: -5.000000
        outputBuffer[1] = res.d;               // Expect: 0.000000
    }

    {
        var dpx : dpfloat3 = dpfloat3(float3(2.0f, -3.0f, -1.0f), float3(-2.0f, 3.0f, -1.0f));
        var res : dpfloat3 = __fwd_diff(diffDetach)(dpx);
        outputBuffer[2] = res.p[0];            // Expect: 2.000000
        outputBuffer[3] = res.d[0];            // Expect: 0.000000
        outputBuffer[4] = res.p[1];            // Expect: -3.000000
        outputBuffer[5] = res.d[1];            // Expect: 0.000000
        outputBuffer[6] = res.p[2];            // Expect: -1.000000
        outputBuffer[7] = res.d[2];            // Expect: 0.000000
    }

    {
        var dpx : dpfloat = dpfloat(-5.0, 1.0);
        __bwd_diff(diffDetach)(dpx, 1.0);
        outputBuffer[8] = dpx.d; // Expect: 0.000000
    }

    {
        var dpx : dpfloat2 = dpfloat2(float2(1.0, -2.0), float2(1.0, 1.0));
        __bwd_diff(diffDetach)(dpx, float2(2.0, -3.0));
        outputBuffer[9] = dpx.d[0]; // Expect: 0.000000
        outputBuffer[10] = dpx.d[1]; // Expect: 0.000000
    }
}
