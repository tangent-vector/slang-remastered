//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[BackwardDifferentiable]
func assign(rs : inout float, v : float)
{
    rs = v;
}

[BackwardDifferentiable]
func f(p : inout float, x : float)
{
    assign(p, x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var x = diffPair(5.0, 0.0);
    var pp = diffPair(1.0, 3.0);
    __bwd_diff(f)(pp, x);

    outputBuffer[0] = pp.p; // should be 1, since bwd_diff does not write back new primal val.
    outputBuffer[1] = x.d; // 3
}