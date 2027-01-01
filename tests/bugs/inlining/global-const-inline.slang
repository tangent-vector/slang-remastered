//TEST:COMPARE_COMPUTE(targets=all):

@Compile let CONSTANT : float3 = float3(16);

func test(value : int) -> int
{
    return value*int(CONSTANT.x) + value;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let index = int(dispatchThreadID.x);
    let value = test(index);
    outputBuffer[index] = value;
}