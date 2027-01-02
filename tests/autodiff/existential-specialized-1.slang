// Test that specializing a differentiable function taking an interface-typed
// parameter does not lose derivative information.
//
// When a differentiable function accepts an interface-typed parameter, and the
// caller passes a concrete type directly, the compiler can see the exact type
// and may want to specialize/devirtualize the call. However, doing so too early
// (before autodiff) may change the identity of the callee, causing the
// derivative function mapping to be lost.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[anyValueSize(16)]
interface IInterface : IDifferentiable
{
    [Differentiable]
    func calc(x : float) -> float;
}

struct A : IInterface
{
    var data1 : int;

    init(data1 : int) { this.data1 = data1; }

    [Differentiable]
    func calc(x : float) -> float { return x * x * x * float(data1); }
}

struct B : IInterface
{
    var data1 : int;
    var data2 : int;

    init(data1 : int, data2 : int) { this.data1 = data1; this.data2 = data2; }

    [Differentiable]
    func calc(x : float) -> float { return x * x * float(data1) * float(data2); }
}

// A differentiable function that takes an interface-typed parameter.
// The compiler could specialize this when the concrete type is known at the call site,
// but must preserve differentiability when doing so.
[Differentiable]
func doThing(obj : IInterface, x : float) -> float
{
    return obj.calc(x);
}

// Calls doThing with a concrete A instance.
// The type flowing into the interface parameter is statically known,
// making this a candidate for specialization/devirtualization.
[Differentiable]
func callWithA(x : float) -> float
{
    let obj = A(2);
    return doThing(obj, x);
}

// Calls doThing with a concrete B instance.
[Differentiable]
func callWithB(x : float) -> float
{
    let obj = B(2, 3);
    return doThing(obj, x);
}

//TEST_INPUT: type_conformance A:IInterface = 0
//TEST_INPUT: type_conformance B:IInterface = 1

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // A.calc(x) = 2*x^3, derivative = 6*x^2
    // fwd_diff at x=1.0, dx=2.0: 6*1*2 = 12
    outputBuffer[0] = fwd_diff(callWithA)(DifferentialPair<float>(1.0, 2.0)).d;

    // B.calc(x) = 6*x^2, derivative = 12*x
    // fwd_diff at x=1.5, dx=1.0: 12*1.5*1 = 18
    outputBuffer[1] = fwd_diff(callWithB)(DifferentialPair<float>(1.5, 1.0)).d;

    // bwd_diff of A.calc at x=1.0, dout=2.0: 6*1*2 = 12
    {
        var dpx = diffPair(1.0);
        bwd_diff(callWithA)(dpx, 2.0);
        outputBuffer[2] = dpx.d;
    }

    // bwd_diff of B.calc at x=1.5, dout=1.0: 12*1.5*1 = 18
    {
        var dpx = diffPair(1.5);
        bwd_diff(callWithB)(dpx, 1.0);
        outputBuffer[3] = dpx.d;
    }

    // CHECK: 12.0
    // CHECK: 18.0
    // CHECK: 12.0
    // CHECK: 18.0
}

// REPORT-NOT: generated