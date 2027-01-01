// multi-level-break-switch.slang

//TEST:COMPARE_COMPUTE(targets=all):

func test(t : int, r : int) -> int
{
    var result : int = 0;
outter:
    switch (t)
    {
    case 0:
    case 1:
    jLoop:
        for (var j : int = 0; j < 3; j++)
        {
            switch (r)
            {
            case 0:
                break outter;
            case 1:
                break jLoop;
            default:
            {
                result++;
                break;
            }
            }
        }
        result++;
        break;
    case 2:
        return 100;
    }
    return result;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    outputBuffer[0] = test(dispatchThreadID.x, 0);
    outputBuffer[1] = test(dispatchThreadID.x, 1);
    outputBuffer[2] = test(dispatchThreadID.x, 2);
    outputBuffer[3] = 0;
}
