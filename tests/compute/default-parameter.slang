//TEST:COMPARE_COMPUTE(targets=all):
//TEST:COMPARE_COMPUTE(targets=vk):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func helper(val : int, a : int = 16) -> int
{
    return val + a;
}

func test(val : int) -> int
{
    return helper(val) + helper(val, 256);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var inVal : int = int(dispatchThreadID.x);
    var outVal : int = test(inVal);
    outputBuffer[dispatchThreadID.x] = outVal;
}