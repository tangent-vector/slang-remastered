// Test calling differentiable function through dynamic dispatch.

//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[anyValueSize(16)]
interface IInterface
{
    [ForwardDifferentiable]
    static func calc(x : float) -> float;
}

struct A : IInterface
{
    [ForwardDifferentiable]
    static func calc(x : float) -> float { return x * x * x; }
}

struct B : IInterface
{
    [ForwardDifferentiable]
    static func calc(x : float) -> float { return x * x; }
}

[ForwardDifferentiable]
func sqr(obj : IInterface, x : float) -> float
{
    return obj.calc(x);
}

//TEST_INPUT: type_conformance A:IInterface = 0
//TEST_INPUT: type_conformance B:IInterface = 1

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var obj = createDynamicObject<IInterface>(dispatchThreadID.x, 0); // A
    outputBuffer[0] = __fwd_diff(sqr)(obj, DifferentialPair<float>(2.0, 1.0)).d; // A.calc, expect 12

    obj = createDynamicObject<IInterface>(dispatchThreadID.x + 1, 0); // B
    outputBuffer[1] = __fwd_diff(sqr)(obj, DifferentialPair<float>(1.5, 1.0)).d; // B.calc, expect 3

    outputBuffer[2] = obj.calc.fwd_diff(DifferentialPair<float>(1.5, 1.0)).d; // B.calc, expect 3
}
