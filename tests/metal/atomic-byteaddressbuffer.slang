//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0]):name=uintBuffer
param uintBuffer : RWByteAddressBuffer;

//TEST_INPUT: ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 ], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    uintBuffer.InterlockedAdd(0, 1);
    var oldValue : int;
    //LIB: call {{.*}}.atomic.global.add.u.i32
    uintBuffer.InterlockedAdd(0, 1, oldValue);
    // BUF: 1
    outputBuffer[0] = float(oldValue);

    uintBuffer.InterlockedAdd(0, 1, oldValue);
    // BUF: 2
    outputBuffer[1] = float(int(oldValue));

    uintBuffer.InterlockedCompareExchange(0, 3, 4, oldValue);
    // BUF: 3
    outputBuffer[2] = float(int(oldValue));

    uintBuffer.InterlockedOr(0, 3, oldValue);
    // BUF: 4
    outputBuffer[3] = float(oldValue); // 4

    uintBuffer.InterlockedExchange(0, 4, oldValue);
    // BUF: 7
    outputBuffer[4] = float(oldValue); // 7

    uintBuffer.InterlockedMin(0, 3, oldValue);
    // BUF: 4
    outputBuffer[5] = float(oldValue); // 4

    uintBuffer.InterlockedMax(0, 4, oldValue);
    // BUF: 3
    outputBuffer[6] = float(oldValue); // 3

    uintBuffer.InterlockedAnd(0, 7, oldValue);
    // BUF: 4
    outputBuffer[7] = float(oldValue); // 4

    uintBuffer.InterlockedXor(0, 7, oldValue);
    // BUF: 4
    outputBuffer[8] = float(oldValue); // 4

    // BUF: 3
    outputBuffer[9] = float(uintBuffer.Load(0));

}
