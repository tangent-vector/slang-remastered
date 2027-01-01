// Tests automatic synthesis of Differential type requirement.

//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct A : IDifferentiable
{
    var x : float;
    var y : float;

    [__unsafeForceInlineEarly]
    [Differentiable]
    static func dzero() -> Differential
    {
        var b : Differential = Differential(0.0, float.dzero());
        return b;
    }

    [__unsafeForceInlineEarly]
    [Differentiable]
    static func dadd(a : Differential, b : Differential) -> Differential
    {
        var o : Differential = Differential(a.x + b.x, 0.0);
        return o;
    }
}

typealias dpA = DifferentialPair<A>;

[ForwardDifferentiable]
func f(a : A) -> A
{
    var aout : A;
    aout.y = 2 * a.x;
    aout.x = 5 * a.x;

    return aout;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var a : A = A(1.0, 2.0);
        var b : A.Differential = A.Differential(0.2);

        var dpa : dpA = dpA(a, b);

        outputBuffer[0] = __fwd_diff(f)(dpa).d.x;                    // Expect: 1
    }
}
