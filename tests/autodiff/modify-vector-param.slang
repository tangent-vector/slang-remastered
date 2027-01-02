//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dfloat = float.Differential;

struct Params
{
    var vv : float;
}

[Differentiable]
func f(x : float3, v : uint2, p : Params) -> float3
{
    var x : float3 = x; var v : uint2 = v;
    v.x = uint(1 + int(p.vv));

    x.y = x.x * x.x;
    return x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa = diffPair(float3(4.0, 2.0, 3.0));
        var p : Params;
        p.vv = 0.0;
        __bwd_diff(f)(dpa, uint2(1,2), p, float3(1.0,1.0,1.0));

        // CHECK: 9.0
        outputBuffer[0] = dpa.d.x; // Expect: 9.0
    }
}
