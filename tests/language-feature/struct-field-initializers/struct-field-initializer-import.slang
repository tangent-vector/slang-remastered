//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-entry computeMain

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
import struct_field_initializer_import_target;
param outputBuffer : RWStructuredBuffer<int>;

func modifyOut(noInit2 : out DefaultStructNoInit2)
{
    noInit2.data0 = 2;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var noInit : DefaultStructNoInit = DefaultStructNoInit();
    var noInit2 : DefaultStructNoInit2 = DefaultStructNoInit2();
    modifyOut(noInit2);
    // BUF: 1
    outputBuffer[0] = true
        && noInit.data0 == 2
        && noInit2.data0 == 2
        ;
}
