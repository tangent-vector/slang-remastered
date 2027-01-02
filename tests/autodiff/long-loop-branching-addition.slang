//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[BackwardDifferentiable]
func sin_series(x : float, iterations : int) -> float
{
    var result : float = x;
    var term : float = x;
    var i : int = 1;
    [MaxIters(30)]
    do
    {
        term *= -1.0f * x * x / float(((2 * i) * (2 * i + 1)));
        result += term;
        if(result > 1000000)
        {
            i += 1;
            if(result > 2000000)
            {
                term += 1;
                i += 1;
            }
            else
            {
                i += 1;
            }
        }
        else
        {
            i += 2;
        }
        i += -1;
    } while (i < iterations);
    return result;
}

// Check that the intermediate context of sin_series does not have an array for `i`.
// This test inparticular checks that can identify induction variables through
// branching control flow

// REPORT: checkpointing context of {{[0-9]+}} bytes associated with: 'sin_series'
// REPORT-NOT: FixedArray<int

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var x = diffPair(float.getPi(), 1.0);

    __bwd_diff(sin_series)(x, 30, 1.0f);

    outputBuffer[0] = x.d; // -1.0
}
