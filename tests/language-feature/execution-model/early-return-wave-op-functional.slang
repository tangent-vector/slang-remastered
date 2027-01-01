// Corner case: early return removes threads, then remaining threads do wave ops.
// Thread 0 returns early. Threads {1,2,3} continue and do WaveActiveMin.
// WaveActiveMin({1,2,3}) should be 1 (thread 0 is inactive).

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var idx : int = int(tid.x);

    // Thread 0 returns early with a marker value
    if (idx == 0)
    {
        outputBuffer[idx] = -1;
        return;
    }

    // Threads {1,2,3} are active: WaveActiveMin should be 1
    var minVal : int = WaveActiveMin(idx);
    outputBuffer[idx] = minVal;
}

// Thread 0: returned early → -1
// Threads 1,2,3: WaveActiveMin({1,2,3}) = 1
// CHECK: -1
// CHECK: 1
// CHECK: 1
// CHECK: 1
