//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat3 = DifferentialPair<float3>;
typealias dfloat3 = float3.Differential;

typealias dpfloat2 = DifferentialPair<float2>;
typealias dfloat2 = float2.Differential;

[BackwardDifferentiable]
func simple<T : IFloat>(x : T, y : T) -> T
{
    return x + y;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpx : dpfloat3 = dpfloat3(float3(2.0, 3.0, 4.0), float3(0.0, 0.0, 0.0));
        var dpy : dpfloat3 = dpfloat3(float3(1.5, 2.5, 3.5), float3(0.0, 0.0, 0.0));

        bwd_diff(simple)(dpx, dpy, dfloat3(1.0, 1.0, 1.0));

        outputBuffer[0] = dpx.d.x; // CHECK: 1.0
        outputBuffer[1] = dpy.d.y; // CHECK-NEXT: 1.0
        outputBuffer[2] = dpx.d.z; // CHECK-NEXT: 1.0
    }
}
