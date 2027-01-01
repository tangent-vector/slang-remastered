//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface TestInterface {
    func sample() -> float;
}
struct TestImplementation : TestInterface {
    func sample() -> float {
        return 1.0f;
    }
}

//TEST_INPUT: set inBuffer = new StructuredBuffer<TestInterface>[new TestImplementation{}];
param inBuffer : StructuredBuffer<TestInterface>;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4);
param outputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT: type_conformance TestImplementation:TestInterface=0

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // CHECK: 1.0
    outputBuffer[0] = inBuffer[0].sample();
}