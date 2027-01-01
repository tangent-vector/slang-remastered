// Test calling differentiable function through dynamic dispatch.

//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[anyValueSize(16)]
interface IInterface : IDifferentiable
{
    [Differentiable]
    func calc(x : float) -> float;
}

struct A : IInterface
{
    var data1 : float;

    [Differentiable]
    init(data1 : float) { this.data1 = data1; }

    [Differentiable]
    func calc(x : float) -> float { return x * x * x * data1; }
}

struct B : IInterface
{
    var data1 : float;
    var data2 : float;

    [Differentiable]
    init(data1 : float, data2 : float) { this.data1 = data1; this.data2 = data2; }

    [Differentiable]
    func calc(x : float) -> float { return x * x * data1 * data2; }
}

[Differentiable]
func doThing(obj : IInterface, x : float) -> float
{
    return obj.calc(x);
}

[Differentiable]
func f(id : uint, x : float) -> float
{
    var obj : IInterface;

    if (id == 0)
        obj = A(x); // x^4
    else
        obj = B(x, x); // x^4

    return doThing(obj, x) + doThing(obj, x); // 2 * x^4
}

//TEST_INPUT: type_conformance A:IInterface = 0
//TEST_INPUT: type_conformance B:IInterface = 1

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpx = diffPair(1.0);
        bwd_diff(f)(dispatchThreadID.x, dpx, 2.0);
        outputBuffer[0] = dpx.d; // Expect: 2 * 4 * x^3 * dx = 8 * x^3 * dx = 16
    }

    {
        var dpx = diffPair(1.5);
        bwd_diff(f)(dispatchThreadID.x + 1, dpx, 1.0);
        outputBuffer[1] = dpx.d; // Expect: 2 * 4 * x^3 * dx = 8 * (1.5)^3 * 1.0 = 27
    }
}
