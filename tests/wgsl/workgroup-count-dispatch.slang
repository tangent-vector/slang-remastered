// WorkgroupCount() at run time: a 2 x 3 x 1 dispatch of one-thread groups, and every group reads
// 2, 3, 1.
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):-output-using-type -compute-dispatch 2,3,1

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

// BUF-COUNT-6: 231
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("GroupID")] gid : uint3)
{
    var groups : uint3 = WorkgroupCount();
    outputBuffer[gid.y * groups.x + gid.x] = groups.x * 100 + groups.y * 10 + groups.z;
}
