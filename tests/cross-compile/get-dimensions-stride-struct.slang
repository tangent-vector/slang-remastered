//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct MS
{
    var a : uint;
    var b : uint;
}

//TEST_INPUT:ubuffer(data=[7 2 9 53], stride=8):name buffer0
param buffer0 : RWStructuredBuffer<MS>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var index : int = int(dispatchThreadID.x);
    var count : uint = 0;
    var stride : uint = 0;

    // CHECK: 8
    buffer0.GetDimensions(count, stride);

    outputBuffer[index] = int(stride);
}
