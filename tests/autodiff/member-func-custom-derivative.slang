//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct A
{
    var x : float;

    [ForwardDerivative(diff_f)]
    func f(v : float) -> float
    {
        return v * v;
    }

    func diff_f(v : DifferentialPair<float>) -> DifferentialPair<float>
    {
        return diffPair(v.p * v.p, v.p * v.d * 2.0);
    }
}

[ForwardDifferentiable]
func test(obj : A, v : float) -> float
{
    return obj.f(v);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : A = A(0.0);
    var p = diffPair(3.0, 1.0);
    let rs = __fwd_diff(test)(a, p);
    outputBuffer[0] = rs.d;
}
