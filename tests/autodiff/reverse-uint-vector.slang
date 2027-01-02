//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat3 = DifferentialPair<float3>;
typealias dfloat3 = float3.Differential;

typealias dpfloat2 = DifferentialPair<float2>;
typealias dfloat2 = float2.Differential;

// This test case should hit a lot of conversion insts
// kIROp_MakeVectorFromScalar (both uint and float),
// kIROp_CastIntToFloat, etc..
//
[BackwardDifferentiable]
func test_uint_offset(x : float3, y : float3) -> float3
{
    var u4 : uint3 = uint3(1);

    var u5 : uint3 = u4 + 2;

    return x + y + u5;
}


[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpx : dpfloat3 = dpfloat3(float3(2.0, 3.0, 4.0), float3(0.0, 0.0, 0.0));
        var dpy : dpfloat3 = dpfloat3(float3(1.5, 2.5, 3.5), float3(0.0, 0.0, 0.0));

        __bwd_diff(test_uint_offset)(dpx, dpy, dfloat3(1.0, 2.0, 3.0));
        outputBuffer[0] = dpx.d.y; // Expect: 2
        outputBuffer[1] = dpy.d.y; // Expect: 2
    }

}