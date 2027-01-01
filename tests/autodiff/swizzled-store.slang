//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat2 = DifferentialPair<float2>;
typealias dpfloat3 = DifferentialPair<float3>;
typealias dpfloat4 = DifferentialPair<float4>;

[Differentiable]
func f(x : float3) -> float2
{
    var u : float3;
    u.zy = x.yx;
    return u.zy;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var a : float3 = float3(2.0, 2.0, 2.0);
        var da : float3 = float3(1.0, 0.5, 1.0);

        outputBuffer[0] = fwd_diff(f)(dpfloat3(a, da)).d.x;
    }

    {
        var a : float3 = float3(2.0, 2.0, 2.0);
        var dpa = diffPair(a);

        bwd_diff(f)(dpa, float2(0.5, 1.0));

        outputBuffer[1] = dpa.d.x; // 1.0
        outputBuffer[2] = dpa.d.y; // 0.5
        outputBuffer[3] = dpa.d.z; // 0.0
    }
}
