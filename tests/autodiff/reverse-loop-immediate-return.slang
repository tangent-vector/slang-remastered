
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type -Xslang -O3

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;


[BackwardDerivative(set_bwd)]
func set(idx : uint, x : float)
{
    outputBuffer[idx] = x;
}

func set_bwd(idx : uint, x : inout DifferentialPair<float>)
{
    // For debugging, we'll set the derivative to 1.0
    x = DifferentialPair<float>(x.p, 1.0f);
}

[Differentiable]
func run(
    idx : uint,
    x : float)
{
    var x : float = x;
    if (idx >= 1) return;

    if (idx == 0)
    { }

    for (var i : int = 0; i < 1; i++)
    {
        if (idx > 0)
        {
            return;
        }

        if (idx == 0)
        {
            x = x * 2.0f;
        }
    }

    if (idx == 0)
    { }

    set(idx, x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // bwd_diff
    var dpa : DifferentialPair<float> = DifferentialPair<float>(1.0, 0.0);
    bwd_diff(run)(dispatchThreadID.x, dpa);
    outputBuffer[dispatchThreadID.x] = dpa.d;

    // CHECK: type: float
    // CHECK: 2.0
}
