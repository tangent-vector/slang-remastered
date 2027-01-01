// fwd_diff over bwd_diff is not supported in AD 2.0: the result of `bwd_diff` is not further
// differentiable, so `__fwd_diff(df)` where `df` calls `__bwd_diff(outerF)` must be diagnosed
// rather than crash. See https://github.com/shader-slang/slang/issues/10745.
//TEST:SIMPLE(diag=CHECK): -target spirv -stage compute -entry computeMain
// The second run skips the front-end check via -disable-non-essential-validations, exercising the
// backstop inside maybeTranslateForwardDerivative (the forward-diff translation path).
//TEST:SIMPLE(diag=CHECK): -target spirv -stage compute -entry computeMain -disable-non-essential-validations

param outputBuffer : RWStructuredBuffer<float>;

struct A : IDifferentiable
{
    var x : float;
    var nx : int;
}

[BackwardDifferentiable]
func f(x : A) -> float
{
    var rs : A;
    rs.x = 1.0;
    for (var i : int = 0; i < 2; i++)
        rs.x = rs.x * x.x;
    return rs.x;
}

[BackwardDifferentiable]
func outerF(x : A) -> float
{
    var nx : A;
    nx.x = 1.0;
    for (var i : int = 0; i < 2; i++)
        nx.x = nx.x * x.x;
    nx.nx = 2;//x.nx;
    return f(nx);
}

[BackwardDifferentiable]
func df(x : A) -> float
{
    var ad : A.Differential;
    ad.x = 0.0;
    var p = diffPair(x, ad);
    __bwd_diff(outerF)(p, 1.0);
//CHECK:              ^ cannot differentiate the result of a backward-derivative call
//CHECK:              ^ the code produced by 'bwd_diff' is not itself differentiable
    return p.d.x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Given f(x) = x^4,
    // f''(x) = 12 * x^2
    // Expect f''(4) = 192
    var a : A;
    a.x = 4.0;
    a.nx = 54;
    var ad : A.Differential;
    ad.x = 1.0;
    var p = diffPair(a, ad);
    outputBuffer[0] = __fwd_diff(df)(p).d;
}
