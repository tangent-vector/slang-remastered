//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):
//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 4, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // CHECK: C
    // CHECK: D
    // CHECK: E
    // CHECK: F
    outputBuffer[dispatchThreadID.y] = dispatchThreadID.y + 12;
}
