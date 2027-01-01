// structured-buffer-load.slang

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHK):

// readBuffer.Load(0)=3, readBuffer[1]=5, readWriteBuffer.Load(2)=7, readWriteBuffer[3]=49 -> sum=64=0x40
//TEST_INPUT:ubuffer(data=[3 5 0 0], stride=4):name=readBuffer
param readBuffer : StructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[0 0 7 49], stride=4):name=readWriteBuffer
param readWriteBuffer : RWStructuredBuffer<uint>;

// int4 variant to exercise non-scalar element type on WGSL/Metal:
// element[0]=(30,0,0,0), element[1]=(0,25,0,0) -> a.x+b.y=55=0x37
//TEST_INPUT:ubuffer(data=[30 0 0 0  0 25 0 0], stride=16):name=int4ReadBuffer
param int4ReadBuffer : StructuredBuffer<int4>;

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[numthreads(1, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var result : uint = readBuffer.Load(0);
    result += readBuffer[1];
    result += readWriteBuffer.Load(2);
    result += readWriteBuffer[3];
    outputBuffer[0] = result;
    //CHK:40

    outputBuffer[1] = outputBuffer.Load(0);
    //CHK-NEXT:40

    var a : int4 = int4ReadBuffer.Load(0);
    var b : int4 = int4ReadBuffer[1];
    outputBuffer[2] = uint(a.x + b.y);
    //CHK-NEXT:37
}
