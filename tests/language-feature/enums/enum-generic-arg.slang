//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

// Test that enum values can be used as compile time constants
// to specialize generics.

[Flags]
enum BitFlags
{
    One, Two, Three
}

func test<let F : BitFlags>() -> int
{
    return F;
}

func testInt<let f : int>() -> int
{
    return f;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    // CHECK: 3
    outputBuffer[0] = test<BitFlags.One | BitFlags.Two>();

    // CHECK: 3
    outputBuffer[1] = testInt<BitFlags.One | BitFlags.Two>();
}
