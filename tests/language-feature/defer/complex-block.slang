//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var i : int = 0;
    var j : int = 0;
    defer {
        if (j == 2)
        {
            outputBuffer[i++] = j;
        }
        else
        {
            outputBuffer[i++] = 2048;
        }
    }
    defer {
        if (j == 1)
        {
            outputBuffer[i++] = j;
        }
        else
        {
            outputBuffer[i++] = 1024;
        }
        j++;
    }
    outputBuffer[i++] = j;
    j++;
}
