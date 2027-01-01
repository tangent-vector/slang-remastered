//TEST:SIMPLE(filecheck=CHECK): -stage compute -entry computeMain -target spirv
//CHECK: computeMain

//TEST_INPUT:ubuffer(data=[9 9 9 9], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var vvv : vector<float32_t, 4> = vector<float32_t, 4>(0);
    var ret : float32_t = 0.0f;
    if (vvv.y < 1.0f)
    {
        ret = 1.0f;
    }
    else
    {
        if (vvv.y > 1.0f && outputBuffer[3] == 3)
        {
            ret = 0.0f;
        } else {
            if (true) {}
        }
    }
    outputBuffer[int(dispatchThreadID.x)] = int(ret);
}
