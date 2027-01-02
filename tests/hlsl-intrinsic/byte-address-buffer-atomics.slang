//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type

// METALLIB: computeMain

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:set bbuffer = ubuffer(data=[0 0 0 0])
param bbuffer : RWByteAddressBuffer;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var originalValue : uint;
    bbuffer.InterlockedAdd(0, 1);

    bbuffer.InterlockedAdd(0, 1, originalValue);
    outputBuffer[4] = int(originalValue);

    bbuffer.InterlockedMax(0, 3);
    bbuffer.InterlockedMax(0, 4, originalValue);
    outputBuffer[5] = int(originalValue);

    bbuffer.InterlockedMin(0, 2);
    bbuffer.InterlockedMin(0, 2, originalValue);
    outputBuffer[6] = int(originalValue);

    bbuffer.InterlockedOr(0, 1);
    bbuffer.InterlockedOr(0, 1, originalValue);
    outputBuffer[7] = int(originalValue);

    bbuffer.InterlockedXor(0, 4);
    bbuffer.InterlockedXor(0, 4, originalValue);
    outputBuffer[8] = int(originalValue);

    bbuffer.InterlockedAnd(0, 7);
    bbuffer.InterlockedAnd(0, 7, originalValue);
    outputBuffer[9] = int(originalValue);

    bbuffer.InterlockedCompareExchange(4, 0, 1, originalValue);
    outputBuffer[10] = int(originalValue);

    bbuffer.InterlockedExchange(8, 3, originalValue);
    outputBuffer[11] = int(originalValue);

    bbuffer.InterlockedCompareStore(12, 0, 3);

    // CHECK: 3
    // CHECK: 1
    // CHECK: 3
    // CHECK: 3
    outputBuffer[0] = int(bbuffer.Load(0));
    outputBuffer[1] = int(bbuffer.Load(4));
    outputBuffer[2] = int(bbuffer.Load(8));
    outputBuffer[3] = int(bbuffer.Load(12));
    // CHECK: 1
    // CHECK: 3
    // CHECK: 2
    // CHECK: 3
    // CHECK: 7
    // CHECK: 3
    // CHECK: 0
    // CHECK: 0
}