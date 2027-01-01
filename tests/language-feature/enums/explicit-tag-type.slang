// explicit-tag-type.slang

// Test that the underlying "tag type" of an `enum` can be set.

//TEST:COMPARE_COMPUTE(targets=all):

enum Channel : uint
{
    Red,
    Green,
    Blue,
    Alpha,
}

func test(val : uint) -> uint
{
    var channel : Channel = Channel(val);
    var u : uint = uint(channel) + 1;
    channel = Channel(u & 0x3);
    return uint(channel);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var inVal : uint = tid;
    var outVal : uint = test(inVal);
    outputBuffer[tid] = outVal;
}
