//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

@Compile let levels : uint = 8;

[Differentiable]
func eval(p : float3, output : out float4[levels])
{
    [ForceUnroll] for (var level : int = 0; level < 3; ++level)
    {
        var f : float4 = float4(0.0f);

        // tri-linear time!
        [ForceUnroll] for (var z : int = 0; z < 2; ++z)
        {
            var wx : float = 0;
            if (z != 0)
                wx = p.x;
            else
                wx = p.y;

            f += wx;
        }

        output[level] = f;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var p : float3 = float3(2.0, 3.0, 0);

    var output : float4[levels];
    eval(p, output);
    var dp : DifferentialPair<float3> = DifferentialPair<float3>(p, 0);
    __bwd_diff(eval)(dp, output);

    // Write output
    outputBuffer[0] = dp.d.x;
}
