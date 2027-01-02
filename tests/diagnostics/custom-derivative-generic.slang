//TEST:SIMPLE(diag=diag,non-exhaustive):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;

interface IFoo
{
    static func bar1(x : float) -> float;

    [PrimalSubstitute(bar1)]
/*diag:
     ^^^^^^^^^^^^^^^^ interface requirement cannot have derivative
     ^^^^^^^^^^^^^^^^ cannot associate an interface requirement with a derivative.
*/
    static func bar(x : float) -> float;

    static func dd(x : DifferentialPair<float>) -> DifferentialPair<float>;
}

func f<let N:int>(x : float) -> float
{
    return float(N) * x*x;
}

[ForwardDerivative(IFoo.dd)]
/*diag:
 ^^^^^^^^^^^^^^^^^ interface requirement cannot be used as derivative
 ^^^^^^^^^^^^^^^^^ cannot use an interface requirement as a derivative.
*/
func bbb(x : float) -> float;

[ForwardDerivativeOf(IFoo.bar)]
/*diag:
 ^^^^^^^^^^^^^^^^^^^ interface requirement cannot have derivative
 ^^^^^^^^^^^^^^^^^^^ cannot associate an interface requirement with a derivative.
*/
func dd1(x : DifferentialPair<float>) -> DifferentialPair<float>
{
    return x;
}

[BackwardDerivativeOf(f)]
/*diag:
 ^^^^^^^^^^^^^^^^^^^^ cannot deduce generic arguments for derivative
*/
func df<let N:int>(x : inout DifferentialPair<float>, dOut : float) -> DifferentialPair<float>
{
    var primal = x.p * x.p;
    var diff = 2 * x.p * x.d * N;
    return DifferentialPair<float>(primal, diff);
}
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(3.0, 1.0);
        outputBuffer[1] = __fwd_diff(f<3>)(dpa).d; // Expect: 6.0
    }
}
