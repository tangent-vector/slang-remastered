//TEST:SIMPLE(filecheck=CHECK): -target spirv -profile glsl_460
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF, cache-device=false):

// Check that when generating spirv directly, we use a loop
// to copy large arrays in a local variable to a buffer, instead of emitting
// unrolled code that reads each element of the array individually.

struct WorkData
{
    var B : int[1024];
}

//TEST_INPUT:set resultBuffer = out ubuffer(data=[0 0 0 0], stride=4, count=1024)
param resultBuffer : RWStructuredBuffer<WorkData>;

// CHECK: OpLoopMerge
// CHECK: OpLoopMerge

// BUF: 0
// BUF: 1
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var wd : WorkData;
    for (var i : int = 0; i < 1024; i++)
        wd.B[i] = i;
    resultBuffer[0] = wd;
}
