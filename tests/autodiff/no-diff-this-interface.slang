//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;

interface IFoo
{
    // Since IFoo is not inheriting from IDifferentiable,
    // The `this` parameter should be considered as `no_diff` when `getVal`
    // is called through this interface.
    [ForwardDifferentiable]
    func getVal(y : float) -> float;
}

struct A : IDifferentiable, IFoo
{
    var x : float;

    // This `getVal` implementation will have `this` parameter treated as
    // differentiable. In order for this method to satisfy the `IFoo.getVal`
    // requirement, we need to synthesize a method with `[NoDiffThis]` attribute
    // that calls this.
    [ForwardDifferentiable]
    func getVal(y : float) -> float{ return x * x + y * y; }
}

[ForwardDifferentiable]
static func f<T:IFoo>(obj : T, y : float) -> float
{
    return obj.getVal(y);
}

[ForwardDifferentiable]
static func f2(obj : IFoo, y : float) -> float
{
    return obj.getVal(y);
}

[ForwardDifferentiable]
func f3(obj : A, y : float) -> float
{
    return obj.getVal(y);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : A;
    a.x = 2.0;
    var ad : A.Differential;
    ad.x = 1.0;

    let rs = __fwd_diff(f)(a, dpfloat(3.0, 1.0));
    outputBuffer[0] = rs.p; // Expect: 13.0
    outputBuffer[1] = rs.d; // Expect: 6.0

    let rs2 = __fwd_diff(f2)(a, dpfloat(3.0, 1.0));
    outputBuffer[2] = rs2.p; // Expect: 13.0
    outputBuffer[3] = rs2.d; // Expect: 6.0

    // By calling A.getVal directly, we will invoke the implementation
    // that differentiates the `this` argument.
    let rs3 = __fwd_diff(f3)(DifferentialPair<A>(a, ad), dpfloat(3.0, 1.0));
    outputBuffer[4] = rs3.p; // Expect: 13.0
    outputBuffer[5] = rs3.d; // Expect: 10.0
}
