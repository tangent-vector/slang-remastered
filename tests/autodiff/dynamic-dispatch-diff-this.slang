// Test differentiating `this` of an existential type WITHOUT [NoDiffThis].
// The interface extends IDifferentiable, implementations have differentiable fields.
// Gradient should flow to the fields of `this` through the existential.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

[anyValueSize(16)]
interface IFoo : IDifferentiable
{
    [Differentiable]
    func calc(x : float) -> float;
}

struct A : IFoo
{
    var a : float;

    [Differentiable]
    init(a : float) { this.a = a; }

    [Differentiable]
    func calc(x : float) -> float
    {
        // f(a, x) = a * x^2
        // df/da = x^2, df/dx = 2*a*x
        return a * x * x;
    }
}

[Differentiable]
func run(obj : IFoo, x : float) -> float
{
    return obj.calc(x);
}

// Construct the object inside [Differentiable] context using differentiable
// constructor, allowing gradient to flow through `this`.
[Differentiable]
func f_with_diff_this(param : float, x : float) -> float
{
    var obj : IFoo = A(param);
    return run(obj, x);
}

//TEST_INPUT: type_conformance A:IFoo = 0

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // Differentiate w.r.t. both `param` and `x`.
    // f(param, x) = param * x^2
    // df/dparam = x^2 = 9.0 at x=3
    // df/dx = 2*param*x = 2*2*3 = 12.0
    {
        var pParam = diffPair(2.0);
        var pX = diffPair(3.0);
        bwd_diff(f_with_diff_this)(pParam, pX, 1.0);
        outputBuffer[0] = pParam.d; // df/dparam = x^2 = 9.0
        outputBuffer[1] = pX.d;     // df/dx = 2*param*x = 12.0
    }
    // CHECK: 9.0
    // CHECK: 12.0
}
