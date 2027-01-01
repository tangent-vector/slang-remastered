//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct B : IDifferentiable
{
    typealias Differential = B;
    var z : float3;
    var k : float.Differential[10];
}

struct A : IDifferentiable
{
    typealias Differential = B;

    [DerivativeMember(B.z)]
    var x : float3;
    [DerivativeMember(B.k)]
    var y : float[10];

    [__unsafeForceInlineEarly]
    [Differentiable]
    static func dzero() -> Differential
    {
        var b : B = B(0.0);
        return b;
    }

    [__unsafeForceInlineEarly]
    [Differentiable]
    static func dadd(a : Differential, b : Differential) -> Differential
    {
        var o : B = B(a.z + b.z);
        return o;
    }
}

typealias dpA = DifferentialPair<A>;

[ForwardDifferentiable]
func f(a : A) -> A
{
    var aout : A;

    aout.y[5] = (2 * a.x).y;
    aout.y[2] = (3 * a.y[4]);
    aout.x = float3(5 * a.x.z, 3 * a.x.y, 0.5 * a.x.x);

    return aout;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var arr : float[10] = float[10](1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0);
        var a : A = A(float3(1.0, 2.0, 3.0), arr);

        var d_arr : float[10] = float[10](0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0);
        var b : B = B(float3(1.0, 0.5, 0.3), d_arr);

        var dpa : dpA = dpA(a, b);

        outputBuffer[0] = __fwd_diff(f)(dpa).d.z.z;  // Expect: 0.5
        outputBuffer[1] = __fwd_diff(f)(dpa).d.k[5]; // Expect: 1
        outputBuffer[2] = __fwd_diff(f)(dpa).d.k[2]; // Expect: 1.5
    }
}
