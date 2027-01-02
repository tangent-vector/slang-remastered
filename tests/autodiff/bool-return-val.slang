//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct NonDiff
{
    var a : float;
}

[ForwardDifferentiable]
func myFunc(fIn : NonDiff, x : inout float) -> bool
{
    x = pow(x, fIn.a);
    return x > 100.0f;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : float = 10.0;
    var fIn : NonDiff = NonDiff(a);
    var dpx : DifferentialPair<float> = DifferentialPair<float>(4.0f, 1.0f);
    var res : bool = __fwd_diff(myFunc)(fIn, dpx);

    outputBuffer[0] = float(res?1:0);
}