// Test calling backward differentiable function through dynamic dispatch.

//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[anyValueSize(16)]
interface IInterface
{
    [BackwardDifferentiable]
    func calc(x : float) -> float;
}

struct A : IInterface
{
    var a : float;
    [BackwardDifferentiable]
    [NoDiffThis]
    func calc(x : float) -> float { return a*x*x; }
}

struct B : IInterface
{
    var a : float;
    [BackwardDifferentiable]
    [NoDiffThis]
    func calc(x : float) -> float { return a*x*x*x; }
}

[BackwardDifferentiable]
func run(obj : IInterface, x : float) -> float
{
    return obj.calc(x);
}

func getDynObject(id : uint, a : float) -> IInterface
{
    if (id == 0)
    {
        var obj : A;
        obj.a = a;
        return obj;
    }
    else
    {
        var obj : B;
        obj.a = a;
        return obj;
    }
}

//TEST_INPUT: type_conformance A:IInterface = 0
//TEST_INPUT: type_conformance B:IInterface = 1

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var obj = createDynamicObject<IInterface>(dispatchThreadID.x, 0.5f); // A
    var p = diffPair(3.0);

    bwd_diff(run)(obj, p, 1.0f);
    outputBuffer[0] = p.d; // A.calc, expect 3

    obj = createDynamicObject<IInterface>(dispatchThreadID.x + 1, 1.5f); // B
    p = diffPair(3.0);
    bwd_diff(run)(obj, p, 1.0f);
    outputBuffer[1] = p.d; // B.calc, expect 40.5
}
