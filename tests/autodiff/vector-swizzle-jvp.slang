//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat2 = DifferentialPair<float2>;
typealias dpfloat3 = DifferentialPair<float3>;
typealias dpfloat4 = DifferentialPair<float4>;

[ForwardDifferentiable]
func f(x : float3) -> float2
{
    return x.zy;
}

[ForwardDifferentiable]
func g(x : float3, y : float4) -> float2
{
    var a : float3 = x + y.zyx;
    var b : float2 = x.zx - y.yw;
    return a.yz * b + 2 * x.xy * y.yz;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var a : float3 = float3(2.0, 2.0, 2.0);
        var da : float3 = float3(1.0, 0.5, 1.0);

        outputBuffer[0] = __fwd_diff(f)(dpfloat3(a, da)).d.x;  // Expect: 1
        outputBuffer[1] = __fwd_diff(f)(dpfloat3(a, da)).d.y;  // Expect: 0.5

        var x : float3 = float3(0.5, 2.0, 0.5);
        var y : float4 = float4(-1.5, 1.0, 4.0, 2.0);
        var dx : float3 = float3(1.0, 0.0, -1.0);
        var dy : float4 = float4(0.0, 0.5, -0.25, 1.0);

        outputBuffer[2] = __fwd_diff(g)(dpfloat3(x, dx), dpfloat4(y, dy)).d.x; // Expect: -2.25
        outputBuffer[3] = __fwd_diff(g)(dpfloat3(x, dx), dpfloat4(y, dy)).d.y; // Expect: 0.5

    }
}
