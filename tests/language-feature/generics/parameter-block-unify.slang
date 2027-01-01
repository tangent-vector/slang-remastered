//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

struct TestStruct<Format:__BuiltinIntegerType, let count : int>
{
    var f : Format;
}

func testFunction<Format : __BuiltinIntegerType, let count : int>(data : TestStruct<Format, count>) -> Format
{
    return data.f + __int_cast<Format>(count);
}

//TEST_INPUT: set testBlock = new TestStruct<int, 12>{1}
param testBlock : ParameterBlock<TestStruct<int, 12>>;

//TEST_INPUT: set testBlock2 = new TestStruct<int, 12>{2}
param testBlock2 : ConstantBuffer<TestStruct<int, 2>>;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // CHECK: 13
    outputBuffer[0] = testFunction(testBlock);
    // CHECK: 13
    outputBuffer[1] = testFunction<int, 12>(testBlock);
    // CHECK: 4
    outputBuffer[2] = testFunction(testBlock2);
}