
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func modify(v : inout int)
{
    v = 2;
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] v : int3)
{
    var u : int3 = v;
    // METAL: int [[TEMP:[a-zA-Z0-9_]+]] = [[OUT:[a-zA-Z0-9_]+]].x;
    // METAL: modify{{.*}}(&[[TEMP]])
    // METAL: [[OUT]].x = [[TEMP]];

    modify(u.x);
    // BUF: 2
    outputBuffer[0] = u.x + u.y;
}
