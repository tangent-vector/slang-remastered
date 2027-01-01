//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-entry computeMain

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

@Strand var myTwo : int = 2;
@Strand var myThree : int = 1+2;

struct DefaultStructNoInit
{
    var data0 : int = 0;
    var data1 : int = myTwo;
    var data2 : int = 2;
}
struct DefaultStructWithInit
{
    var data0 : int = 3;
    var data1 : int = myThree;
    var data2 : int;
    init()
    {
        data2 = 3;
    }
}
struct DefaultStructWithInit2
{
    var data0 : int = 4;
    var data1 : int = 1;
    var data2 : int = 1;
    init()
    {
        data1 = 4;
        data2 = 4;
    }
}
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var noInit : DefaultStructNoInit = DefaultStructNoInit();
    noInit.data0 = 2;
    var withInit : DefaultStructWithInit = DefaultStructWithInit();
    var withInit2 : DefaultStructWithInit2 = DefaultStructWithInit2();
    // BUF: 1
    outputBuffer[0] = true
        && noInit.data0 == 2
        && noInit.data1 == 2
        && noInit.data2 == 2

        && withInit.data0 == 3
        && withInit.data1 == 3
        && withInit.data2 == 3

        && withInit2.data0 == 4
        && withInit2.data1 == 4
        && withInit2.data2 == 4
        ;
}
