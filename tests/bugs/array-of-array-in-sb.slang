//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

struct S
{
    var vertices : int[3][3];
}

//TEST_INPUT:set cs = cbuffer(data=[1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1])
param cs : ConstantBuffer<S>;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0], stride=4),name=s_buf
param s_buf : RWStructuredBuffer<S>;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// CHECK: 6

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    s_buf[0].vertices[1][1] = 5;
    outputBuffer[0] = s_buf[0].vertices[1][1] + cs.vertices[1][0];
}