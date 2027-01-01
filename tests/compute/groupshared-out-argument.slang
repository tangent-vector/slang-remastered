// Thread-group-shared memory passed to an `out` or `inout` parameter, or as a `[mutating]`
// receiver, is written when the call returns. A common pattern has one invocation receive the old
// value of an atomic in a `groupshared` variable, and a barrier then publish it to the group.
// Each case below writes shared memory that way from the first invocation, including an `int`
// element passed to an `inout uint` parameter through an implicit conversion, and every
// invocation reads the results after the barrier.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[5], stride=4):name=counters
param counters : RWStructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[0 7], stride=4):name=counterBytes
param counterBytes : RWByteAddressBuffer;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

struct Counter
{
    var n : uint;

    [mutating]
    func bump()
    {
        n += 10;
    }
}

@Group var gOffset : uint;
@Group var gOffsets : uint[2];
@Group var gValue : int;
@Group var gConverted : int[2];
@Group var gCounter : Counter;

func writeOut(v : out int)
{
    v = 3;
}

func addTwo(v : inout uint)
{
    v += 2;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("GroupIndex")] i : uint)
{
    if (i == 0)
    {
        InterlockedAdd(counters[0], 4u, gOffset);
        counterBytes.InterlockedAdd(4, 4u, gOffsets[1]);
        writeOut(gValue);
        gConverted[1] = 40;
        addTwo(gConverted[1]);
        gCounter.n = 1;
        gCounter.bump();
    }
    GroupMemoryBarrierWithGroupSync();

    outputBuffer[i] = gOffset + i;
    outputBuffer[4 + i] = gOffsets[1] + i;
    outputBuffer[8 + i] = uint(gValue) + i;
    outputBuffer[12 + i] = uint(gConverted[1]) + i;
    outputBuffer[16 + i] = gCounter.n + i;
}

// CHECK: 5
// CHECK-NEXT: 6
// CHECK-NEXT: 7
// CHECK-NEXT: 8
// CHECK-NEXT: 7
// CHECK-NEXT: 8
// CHECK-NEXT: 9
// CHECK-NEXT: 10
// CHECK-NEXT: 3
// CHECK-NEXT: 4
// CHECK-NEXT: 5
// CHECK-NEXT: 6
// CHECK-NEXT: 42
// CHECK-NEXT: 43
// CHECK-NEXT: 44
// CHECK-NEXT: 45
// CHECK-NEXT: 11
// CHECK-NEXT: 12
// CHECK-NEXT: 13
// CHECK-NEXT: 14
