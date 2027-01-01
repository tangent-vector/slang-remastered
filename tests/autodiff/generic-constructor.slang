//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IFoo : IDifferentiable
{
    [Differentiable]
    init(v : Differential);
}

struct Impl : IFoo
{
    var x : float;

    [Differentiable]
    init(v : Differential)
    {
        x = v.x;
    }

    // We have to add this __init so that the following code can still work:
    // Impl.Differential v0 = { (float)x };
    // because when there is a explicit constructor defined, we will not fall back
    // to legacy constructor. So this construction will fail.
    [Differentiable]
    init(v : float)
    {
        x = v;
    }
}

[Differentiable]
func test(x : float) -> float
{
    var v0 : Impl.Differential = Impl.Differential(x);
    var v1 = Impl(v0);
    return v1.x * v1.x;
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint)
{
    var p = diffPair(3.0, 0.0);
    bwd_diff(test)(p, 1.0);
    outputBuffer[tid] = p.d;
    // CHECK: 6.0
}
