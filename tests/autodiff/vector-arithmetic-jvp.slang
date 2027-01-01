//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat2 = DifferentialPair<float2>;
typealias dpfloat3 = DifferentialPair<float3>;
typealias dpfloat4 = DifferentialPair<float4>;

[ForwardDifferentiable]
func f(x : float3) -> float3
{
    return x;
}

[ForwardDifferentiable]
func g(x : float3, y : float3) -> float3
{
    var a : float3 = x + y;
    var b : float3 = x - y;
    return a * b + 2 * x * y;
}

[ForwardDifferentiable]
func h(x : float2, y : float2) -> float2
{
    var a : float2 = x + y;
    var b : float2 = x - y;
    return a * b + 2 * x * y;
}

[ForwardDifferentiable]
func j(x : float4, y : float4) -> float4
{
    var a : float4 = x + y;
    var b : float4 = x - y;
    return a * b + 2 * x * y;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var a : float3 = float3(2.0, 2.0, 2.0);
        var b : float3 = float3(1.5, 1.5, 1.5);
        var da : float3 = float3(1.0, 1.0, 1.0);

        var a2 : float2 = float2(2.0, 1.0);
        var b2 : float2 = float2(1.5, -2.0);

        var a4 : float4 = float4(2.0, 1.0, 0.0, 2.0);
        var b4 : float4 = float4(1.5, -2.0, 1.0, 1.5);

        outputBuffer[0] = __fwd_diff(f)(dpfloat3(a, da)).d.z;    // Expect: 1

        outputBuffer[1] = __fwd_diff(g)(
            dpfloat3(a, da),
            dpfloat3(b, float3(2.0, 1.0, 0.0))).d.y;        // Expect: 8

        outputBuffer[2] = __fwd_diff(h)(
            dpfloat2(a2, float2(1.0, 0.0)),
            dpfloat2(b2, float2(1.0, 1.0))).d.x;            // Expect: 8

        outputBuffer[3] = __fwd_diff(j)(
            dpfloat4(a4, float4(1.0)),
            dpfloat4(b4, float4(2.0))).d.w;                 // Expect: 9
    }
}
