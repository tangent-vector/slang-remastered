//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

// note: `WorkgroupSize()` resolves into a compile time constant,
// it is possible `size.x == 5` and others will resolve into `true`
// at compile time. A compute test is required.
[shader("compute")]
[numthreads(5, 2, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint3)
{
    // CHECK: 1
    var size : int3 = WorkgroupSize();
    outputBuffer[0] = true
        && size.x == 5
        && size.y == 2
        && size.z == 1
        ;
}
