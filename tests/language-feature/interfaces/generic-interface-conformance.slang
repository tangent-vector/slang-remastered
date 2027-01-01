// Test that we allow type conformances whose base interface is generic.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

public interface ITestInterface<Real : IFloat> {
    func sample() -> Real;
}

struct TestInterfaceImpl<Real : IFloat> : ITestInterface<Real> {
    func sample() -> Real {
        return x;
    }
    var x : Real;
}

//TEST_INPUT: set data = new StructuredBuffer<ITestInterface<float> >[new TestInterfaceImpl<float>{1.0}];
param data : StructuredBuffer<ITestInterface<float>>;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4);
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT: type_conformance TestInterfaceImpl<float>:ITestInterface<float> = 3

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    let obj = data[0];
    // CHECK: 1
    outputBuffer[0] = int(obj.sample());
}