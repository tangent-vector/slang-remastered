//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var i : int = 0;
    var sum : int = 0;
    [ForceUnroll]
    while (i < 2)
    {
        var j : int = 1;
        [ForceUnroll(2)]
        while (j < 3)
        {
            sum += (i+j);
            j++;
        }
        i++;
    }
    outputBuffer[0] = uint(sum);
}
