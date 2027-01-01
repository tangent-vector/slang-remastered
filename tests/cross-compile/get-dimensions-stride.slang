//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[7 2 9 53], stride=4):name buffer0
param buffer0 : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[23 2], stride=4):name buffer1
param buffer1 : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[-10 17 9 4 2 0], stride=4):name buffer2
param buffer2 : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[-10 17 9 4 2 0], stride=4):name buffer3
param buffer3 : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var index : int = int(dispatchThreadID.x);
    var count : uint = 0;
    var stride : uint = 0;

    if (index == 0)
    {
        // CHECK: 4
        buffer0.GetDimensions(count, stride);
    }
    else if (index == 1)
    {
        // CHECK: 4
        buffer1.GetDimensions(count, stride);
    }
    else if (index == 2)
    {
        // CHECK: 4
        buffer2.GetDimensions(count, stride);
    }
    else if (index == 3)
    {
        // CHECK: 4
        buffer3.GetDimensions(count, stride);
    }

    outputBuffer[index] = int(stride);
}
