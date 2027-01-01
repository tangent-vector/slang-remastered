//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var i : int = 0;
    defer outputBuffer[i++] = 7;

    {
        defer outputBuffer[i++] = 0;
    }

    outputBuffer[i++] = 1;

    {
        defer outputBuffer[i++] = 2;
    }

    for (var j : int = 0; j < 4; ++j)
    {
        {
            defer outputBuffer[i++] = j+3;
            if (j == 2)
                continue;
        }
        outputBuffer[i++] = j+0x13;
    }
}
