// nested-switch.slang

//TEST:COMPARE_COMPUTE(targets=all):

func test(t : int, r : int) -> int
{
    var result : int = 0;
    switch (t)
    {
    case 0:
        switch (r)
        {
        case 0:
            return 1;
        case 2:
            return 2;
        }
    default:
        result = 3;
        break;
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
