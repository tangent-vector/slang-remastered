//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IFoo
{
    [BackwardDifferentiable]
    func test(v : float, offset : uint) -> float3;
}
struct A : IFoo
{
    var x : float;

    func f(v : float, offset : uint) -> float3
    {
        return float3(v * v);
    }

    // Provide a backward diff, but leave out forward diff.
    [BackwardDerivativeOf(f)]
    [TreatAsDifferentiable]
    func diff_f(v : inout DifferentialPair<float>, offset : uint, dOut : float3)
    {
        v = diffPair(v.p, 2 * v.p * dOut.x);
    }

    [BackwardDifferentiable]
    func test(v : float, offset : uint) -> float3
    {
        return f(v, 0);
    }
}

[BackwardDifferentiable]
func test(obj : IFoo, v : float) -> float3
{
    return obj.test(v, 0);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : A = A(0.0);
    var p = diffPair(3.0, 0.0);
    let rs = __bwd_diff(test)(a, p, 1.0);
    outputBuffer[0] = p.d;
}
