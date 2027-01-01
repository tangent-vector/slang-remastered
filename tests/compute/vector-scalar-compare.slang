//TEST:COMPARE_COMPUTE(targets=all):

// Test doing vector comparisons

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 4, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var threadInGroup : int2 = dispatchThreadID.xy;

    var r : int = 0;
    if(all((threadInGroup & 1) == 0))
    {
        r = 0;
    }
    else
    {
        r = 1;
    }

    var index : int = threadInGroup.x + threadInGroup.y * 4;
    outputBuffer[index] = r;
}
