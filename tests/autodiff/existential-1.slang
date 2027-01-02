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
        obj = no_diff(A(2));
    else
        obj = no_diff(B(2, 3));

    return doThing(obj, x);
}

//TEST_INPUT: type_conformance A:IInterface = 0
//TEST_INPUT: type_conformance B:IInterface = 1

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = fwd_diff(f)(dispatchThreadID.x, DifferentialPair<float>(1.0, 2.0)).d; // A.calc, expect 12
    outputBuffer[1] = fwd_diff(f)(dispatchThreadID.x + 1, DifferentialPair<float>(1.5, 1.0)).d; // B.calc, expect 18

    {
        var dpx = diffPair(1.0);
        bwd_diff(f)(dispatchThreadID.x, dpx, 2.0); // A.calc, expect 12
        outputBuffer[2] = dpx.d;
    }

    {
        var dpx = diffPair(1.5);
        bwd_diff(f)(dispatchThreadID.x + 1, dpx, 1.0); // B.calc, expect 18
        outputBuffer[3] = dpx.d;
    }
}
