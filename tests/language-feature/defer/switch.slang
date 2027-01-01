//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func testFunc(i : int, param : int)
{
    var i : int = i;
    defer outputBuffer[i++] = param*3+2;
    switch(param)
    {
    case 0:
        defer outputBuffer[i++] = 1;
        outputBuffer[i++] = 0;
        break;
    case 1:
        defer outputBuffer[i++] = 4;
        outputBuffer[i++] = 3;
        break;
    default:
        defer outputBuffer[i++] = 7;
        outputBuffer[i++] = 6;
        break;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    testFunc(0, 0);
    testFunc(3, 1);
    testFunc(6, 2);
}
