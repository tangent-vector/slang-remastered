//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

struct Buggy<let N : int>
{
    func m(x : float) -> float { return float(N) * x; }

    [BackwardDerivativeOf(m)]
    func mDiff(x : inout DifferentialPair<float>, dResult : float)
    {
        updateDiff(x, float(N) * dResult);
    }
}

[Differentiable]
func test(x : float) -> float
{
    var b : Buggy<2>;
    return b.m(x);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a = diffPair(3.0);
    __bwd_diff(test)(a, 1.0);
    outputBuffer[dispatchThreadID.x] = a.d;
    // CHECK: 2.0
}
