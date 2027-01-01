//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;

struct A : IDifferentiable
{
    var x : float;

    [ForwardDifferentiable]
    func getVal(y : float) -> float{ return x * x + y * y; }

    [ForwardDifferentiable]
    [NoDiffThis]
    func getVal2(y : float) -> float { return x * x + y * y; }

    [ForwardDifferentiable]
    static func f(obj : A, y : float) -> float
    {
        return obj.getVal(y);
    }

    [ForwardDifferentiable]
    static func f2(obj : A, y : float) -> float
    {
        return obj.getVal2(y);
    }
}


[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : A;
    a.x = 2.0;
    var ad : A.Differential;
    ad.x = 1.0;

    let rs = __fwd_diff(A.f)(DifferentialPair<A>(a, ad), dpfloat(3.0, 1.0));
    outputBuffer[0] = rs.p; // Expect: 13.0
    outputBuffer[1] = rs.d; // Expect: 10.0

    let rs2 = __fwd_diff(A.f2)(DifferentialPair<A>(a, ad), dpfloat(3.0, 1.0));
    outputBuffer[2] = rs2.p; // Expect: 13.0
    outputBuffer[3] = rs2.d; // Expect: 6.0
}
