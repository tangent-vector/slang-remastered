// bwd_diff is no longer further differentiable: differentiating `df` (which calls
// `__bwd_diff(outerF)`) must be diagnosed rather than crash, even when the inner function uses a
// `do`/`while` loop. See https://github.com/shader-slang/slang/issues/10745.
//TEST:SIMPLE(diag=CHECK): -target spirv -stage compute -entry computeMain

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
    var i : int = 0;
    [MaxIters(3)]
    do
    {
        nx.x = nx.x * x.x;
        i++;
    }
    while (i < 2);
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
