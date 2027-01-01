//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[BackwardDifferentiable]
func g(x : float, y : out float)
{
    y = (x + 1) * (x + 1);
}

[BackwardDifferentiable]
func f(x : float, y : out float)
{
    g(x, y);
    g(x, y);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var x = diffPair(5.0);
    var yDiffOut : float = 1.0;

    __bwd_diff(f)(x, yDiffOut);

    outputBuffer[0] = x.p; // should be 5, since bwd_diff does not write back new primal val.
    outputBuffer[1] = x.d; // 12.0
}