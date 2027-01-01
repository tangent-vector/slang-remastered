//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -stage compute -entry computeMain
param outputBuffer : RWStructuredBuffer<int>;

//CHECK: error[E30851]

struct DefaultStructNoInit
{
    var data0 : int = 2;
    var data1 : int = 2;

}
extension DefaultStructNoInit
{
}

struct DefaultStructWithInit
{
    var data0 : int;
    var data1 : int = 3;
    var data2 : int;
}
extension DefaultStructWithInit
{
    init()
    {
        data0 = 3;
        data2 = 3;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var noInit : DefaultStructNoInit = DefaultStructNoInit();
    var withInit : DefaultStructWithInit = DefaultStructWithInit();
    // BUF: 1
    outputBuffer[0] = true
        && noInit.data0 == 2
        && noInit.data1 == 2

        && withInit.data0 == 3
        && withInit.data1 == 3
        && withInit.data2 == 3
        ;
}