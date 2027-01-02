// direct-spirv-control-flow.slang

//TEST:COMPARE_COMPUTE(targets=all):

// Test direct SPIRV emit on control fl.

//TEST_INPUT:set resultBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param resultBuffer : RWStructuredBuffer<uint>;

func test(p : uint) -> uint
{
    var result : int = 0;
    if (p == 0)
    {
        result = 5;
    }
    else
    {
        result = 6;
    }
    return uint(result);
}

[shader("compute")]
[numthreads(4,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var threadId : uint = dispatchThreadID.x;
    var result : uint = test(threadId);
    resultBuffer[threadId] = result;
}
