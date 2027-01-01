//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct A
{
    var x : float;

    func f(v : float) -> float
    {
        return v * v;
    }
}

extension A
{
    [ForwardDerivativeOf(f)]
    func diff_f(v : DifferentialPair<float>) -> DifferentialPair<float>
    {
        return diffPair(v.p * v.p, v.p * v.d * 2.0);
    }
}

struct Foo<T : IDifferentiable>
{
    var value : T;
    func doThing() -> T { return value; }
}

extension<T : IDifferentiable> Foo<T>
{
    [ForwardDerivativeOf(doThing)]
    [NoDiffThis]
    func diff_doThing() -> DifferentialPair<T>
    {
        return diffPair(value, T.dzero());
    }
}


[ForwardDifferentiable]
func test(obj : Foo<float>, v : float) -> float
{
    return obj.doThing() * v;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : Foo<float> = Foo<float>(0.0);
    var p = diffPair(3.0, 1.0);
    let rs = __fwd_diff(test)(a, p);
    outputBuffer[0] = rs.d;
}
