//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[BackwardDifferentiable]
func doWork(x : float, y : out float) -> bool
{
    var retVal : bool = false;
    y = 0;
    for (;;)
    {
        if (x == 0.0)
            break;

        var exited : bool = (x == 1.0);

        y += x;

        if (!exited)
        {
            if (x < 1.0)
            {
                var b : float = x * 2.0f;
                y += b;
                exited = true;
            }
        }
        retVal = true;
        break;
    }
    return retVal;
}

[BackwardDifferentiable]
func doWork2(x : float, y : out float) -> bool
{
    y = 0;

    if (x == 0.0) return false;

    [ForceUnroll]
    for (var i : int = 0; i < 2; ++i)
    {
        if (x > 0.0)
        {
            y += x;

            if (x == 1.0) break;

            y += x;
        }
        else
        {
            y += x;
        }
    }
    return true;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpx = diffPair(0.5f, 1.0f);
        __bwd_diff(doWork)(dpx, 1.0f);
        outputBuffer[0] = dpx.d;
    }
    {
        var dpx = diffPair(0.5f, 0.0f);
        __bwd_diff(doWork2)(dpx, 1.0);
        outputBuffer[1] = dpx.d;
    }
}

//CHK: note: no checkpoint contexts to report