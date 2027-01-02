// direct-spirv-control-flow-2.slang

//DISABLE_TEST:SIMPLE:-target spirv -entry computeMain -stage compute
//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

// Test direct SPIR-V emit on control flows.

//TEST_INPUT:set resultBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param resultBuffer : RWStructuredBuffer<uint>;

func test(p : uint) -> uint
{
    var result : int = 0;
    for (var i : int = 0; i < 5; i++)
    {
        result += i*2;
    }
    switch (p)
    {
    case 0:
        result = result - 1;
        break;
    case 1:
        result = result + 1;
        break;
    default:
        result = result * 2;
        break;
    }
    if (p > 2)
    {
        switch (p)
        {
        case 3:
            result++;
            break;
        }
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
