//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

func testBool<let doStuff : bool>() -> float
{
    if (doStuff)
    {
        return 1.0;
    }
    else
    {
        return 2.0;
    }
}

enum Color {
    RED,
    GREEN
}

func testEnum<let e : Color>() -> float
{
    if (e == Color.RED)
    {
        return 3.0;
    }
    else
    {
        return 4.0;
    }
}

[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // CHECK: 1.0
    outputBuffer[0] = testBool<true>();
    // CHECK: 2.0
    outputBuffer[1] = testBool<false>();

    // CHECK: 3.0
    outputBuffer[2] = testEnum<Color.RED>();
    // CHECK: 4.0
    outputBuffer[3] = testEnum<Color.GREEN>();
}
