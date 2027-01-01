//TEST:COMPARE_COMPUTE(targets=all):
// ^ Due to DeviceMemoryBarrier() missing.

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func testFunc(index1 : int, index2 : int, condition : int)
{
    outputBuffer[index1] = 128;
    defer outputBuffer[index1] = 0;

    outputBuffer[index2] = 3;
    DeviceMemoryBarrier();

    if (condition == 0)
    {
        outputBuffer[index2] = 1;
        return;
    }

    if (condition == 1)
    {
        outputBuffer[index2] = 2;
        return;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    for (var i : int = 0; i < 3; ++i)
        testFunc(2*i, 2*i+1, i);
}
