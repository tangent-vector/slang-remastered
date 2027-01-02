//TEST:COMPARE_COMPUTE(targets=all):

struct Thing
{
    var a : int;
    var b : float;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[7 2 9 53], stride=4):name buffer0
param buffer0 : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[23 2], stride=4):name buffer1
param buffer1 : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[-10 17 9 4 2 0], stride=4):name buffer2
param buffer2 : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[1 0 3 0 7 0], stride=8):name buffer3
param buffer3 : RWStructuredBuffer<Thing>;

//TEST_INPUT:ubuffer(data=[1 0 3 0 7 6], stride=0):name buffer4
param buffer4 : RWByteAddressBuffer;

[shader("compute")]
[numthreads(5, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var index : int = int(dispatchThreadID.x);
    var last : int = -1;

    var count : uint = 0; var stride : uint = 0;
    if (index == 0)
    {
        buffer0.GetDimensions(count, stride);
        last = buffer0.Load(int(count - 1));
    }
    else if (index == 1)
    {
        buffer1.GetDimensions(count, stride);
        last = buffer1[count - 1];
    }
    else if (index == 2)
    {
        buffer2.GetDimensions(count, stride);
        last = int(buffer2.Load(int(count - 1)));
    }
    else if (index == 3)
    {
        buffer3.GetDimensions(count, stride);

        last = buffer3.Load(int(count - 1)).a;
    }
    else
    {
        buffer4.GetDimensions(count);
        last = int(buffer4.Load(count - 4));
    }
	outputBuffer[index * 2] = int(count);
    outputBuffer[index * 2 + 1] = last;
}
