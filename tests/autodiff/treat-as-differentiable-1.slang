// Tests automatic synthesis of Differential type and method requirements.

//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IFoo
{
    [Differentiable]
    func f(v : float) -> float;
}

struct B : IFoo
{
    var factor : uint;
    [TreatAsDifferentiable]
    func f(v : float) -> float
    {
        return float(factor) * v;
    }
}

[Differentiable]
func use(o : IFoo, x : float) -> float
{
    return o.f(x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var b : B = B(2);
    var p = diffPair(1.0);
    __bwd_diff(use)(b, p, 1.0);
    outputBuffer[0] = p.d; // Expect 0.0, since [TreatAsDifferentiable] create trivial derivative implementations.
}
