//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

// Test that a enum case can reference a previously defined case.

enum Check { V = 1, X = V+2 }

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    // CHECK: 3
    outputBuffer[0] = Check.X;
}
