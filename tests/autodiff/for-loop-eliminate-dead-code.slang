//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

@Compile let kMaxSurfaceBounces : uint = 2;

[BackwardDifferentiable]
func updatePathContrib(result : inout float3, val : float3)
{
    result = result + val;
}

[BackwardDifferentiable]
func evalPath(pixel : uint2) -> float3
{
    var result : float3 = float3(0.0f);
    var thp : float3 = float3(1.0f);

    [MaxIters(kMaxSurfaceBounces)]
    for (var i : int = 0; uint(i) < kMaxSurfaceBounces; i++)
    {
        var neeContrib : float3 = float3(1.0f);
        updatePathContrib(result, thp * neeContrib);
        thp = thp * float3(0.9f);
    }
    return result;
}

func execute(pixel : uint2)
{
    var dColor : float3 = float3(1.0f);
    __bwd_diff(evalPath)(pixel, dColor);
}

[shader("compute")]
[numthreads(64, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    execute(dispatchThreadID.xy);
}
