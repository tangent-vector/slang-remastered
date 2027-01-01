// general-inline.slang

//TEST:COMPARE_COMPUTE(targets=all):

[ForceInline]
func test(r : int) -> int
{
    var result : int = 0;
    for (var i : int = 0; i < 2; i++)
    {
        for (var j : int = 0; j < 3; j++)
        {
            result++;
            if (r == 0)
            {
                return result;
            }
        }
        if (r == 1)
            return result;
    }
    return result;
}

[ForceInline]
func testVoid(r : int, result : out int)
{
    result = 0;
    for (var i : int = 0; i < 2; i++)
    {
        for (var j : int = 0; j < 3; j++)
        {
            result++;
            if (r == 0)
            {
                return;
            }
        }
        if (r == 1)
            return;
    }
    return;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = test(0);
    outputBuffer[1] = test(1);
    outputBuffer[2] = test(2);

    var rs : int;
    testVoid(2, rs);
    outputBuffer[3] = rs;
}
