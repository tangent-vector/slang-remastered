//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

[anyValueSize(16)]
public interface IFoo
{
    [Differentiable]
    func read() -> float;
}

//TEST_INPUT: type_conformance Foo:IFoo = 1;
//TEST_INPUT: set fPtr = ubuffer(data=[0 0 1 0 0 0 0 0], stride=4)
param fPtr : IFoo*;

public struct Foo : IFoo
{
    [Differentiable]
    func read() -> float
    {
        return 123.0;
    }
}

[Differentiable]
func test() -> float
{
    return fPtr->read();
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let dp = fwd_diff(test)();
    outputBuffer[0] = dp.p; // CHECK: 123.0
}
