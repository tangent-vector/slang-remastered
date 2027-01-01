// enum-equality.slang

// Test that equality (and inequality) of `enum`
// types works as expected.

//TEST:COMPARE_COMPUTE(targets=all):

enum Channel
{
    Red,
    Green,
    Blue,
    Alpha,
}

func test(val : int) -> int
{
    var channel : Channel = Channel(val);

    var result : int = 0;
    if(channel == Channel.Red)      result += 1;
    if(channel != Channel.Green)    result += 16;
    if(channel == Channel.Blue)     result += 16*16;
    if(channel != Channel.Alpha)    result += 16*16*16;

    return result;
}


//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inVal : int = tid;
    var outVal : int = test(inVal);
    outputBuffer[tid] = outVal;
}
