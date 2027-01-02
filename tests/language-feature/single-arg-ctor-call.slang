//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

struct SSS
{
    var v : float3;
    init(a : float3) { v= a; }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var s : SSS = SSS(float3(0));
    // CHECK: 1
    outputBuffer[0] = int(s.v.x + 1);
}
