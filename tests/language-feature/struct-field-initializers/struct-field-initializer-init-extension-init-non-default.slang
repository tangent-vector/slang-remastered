//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-entry computeMain

//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct DefaultStructWithInit
{
    var data0 : int = 3;
    var data1 : int = 0;
}
extension DefaultStructWithInit
{
    init(inData : int)
    {
        data1 = 3;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var withInit : DefaultStructWithInit = DefaultStructWithInit(5);
    // BUF: 1
    outputBuffer[0] = true
        && withInit.data0 == 3
        && withInit.data1 == 3
        ;
}
