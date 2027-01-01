//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct A : IDifferentiable
{
    var x : float;
    var nx : int;
}

[BackwardDifferentiable]
func f(x : A) -> float
{
    return x.x * x.x;
}

[BackwardDifferentiable]
func outerF(x : A) -> float
{
    var nx : A;
    nx.x = x.x * x.x;
    nx.nx = 2;//x.nx;
    return f(nx);
}

[BackwardDifferentiable]
func df(x : A) -> float
{
    var ad : A.Differential;
    ad.x = 1.0;
    return __fwd_diff(outerF)(DifferentialPair<A>(x, ad)).d; // 4*x^3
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
    __bwd_diff(df)(p, 1.0);
    outputBuffer[0] = p.d.x;
}
