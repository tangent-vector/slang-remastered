//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct NestedStruct
{
    var data : int;
}

struct TopStruct
{
    var nestedStruct : NestedStruct = NestedStruct();
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var val : TopStruct = TopStruct();
// BUF: 1
    outputBuffer[0] = int(val.nestedStruct.data == 0);
}
