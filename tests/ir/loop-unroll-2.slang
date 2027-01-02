//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var sum : int = 0;
    [ForceUnroll]
    for (var i : int = 0; i < 2; i++)
    {
        [ForceUnroll(2)]
        for (var j : int = 1; j < 3; j++)
        {
            if (i == 1 && j == 1)
                continue;
            sum += (i+j);
        }
    }
    outputBuffer[0] = uint(sum);
}
