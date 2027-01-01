// gl-33.slang
//TEST:COMPARE_COMPUTE(targets=all):

// Test for GitLab issue # 33

import gl_33_ext;

typealias B = A;

func test(val : int) -> int
{
    var b : B = B(val);
    return b.next();
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name gBuffer
param gBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;

    var val : int = int(tid);
    val = test(val);

    gBuffer[tid] = val;
}
