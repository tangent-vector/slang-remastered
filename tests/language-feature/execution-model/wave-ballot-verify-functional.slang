// Corner case: verify WaveActiveBallot returns correct bit pattern.
// With 4 threads, threads with even index pass `true`, odd pass `false`.
// Expected ballot: bit 0 set (thread 0), bit 2 set (thread 2) = 0x5
//
// Also verify WaveActiveCountBits matches popcount of the ballot.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0 0 0 0 0], stride=4)

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var idx : int = int(tid.x);
    var isEven : bool = (idx & 1) == 0;

    // Ballot: should have bits set for threads 0 and 2
    var ballot : uint4 = WaveActiveBallot(isEven);

    // CountBits of the same predicate: should be 2 (threads 0 and 2)
    var evenCount : uint = WaveActiveCountBits(isEven);

    // Each thread writes ballot.x and the count
    outputBuffer[idx * 2 + 0] = int(ballot.x);
    outputBuffer[idx * 2 + 1] = int(evenCount);
}

// All threads see the same ballot and count
// ballot.x = 0x5 = 5 (bits 0 and 2 set)
// evenCount = 2
// CHECK: 5
// CHECK: 2
// CHECK: 5
// CHECK: 2
// CHECK: 5
// CHECK: 2
// CHECK: 5
// CHECK: 2
