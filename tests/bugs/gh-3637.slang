//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// CHECK: uint64_t
// CHECK-NEXT: 9223372036854775808
// CHECK-NEXT: {{^}}1{{$}}
// CHECK-NEXT: 18446744073709551615

// This tests exhibits a bug in constant folding in which the right shift
// operator unconditionally performs sign-extension.

//TEST_INPUT:ubuffer(count=3, stride=8):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint64_t>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let topBitSet : uint64_t = 0x8000000000000000ull;
    let bottomBitSet : uint64_t = topBitSet >> 63;
    let allBitsSet : uint64_t = uint64_t(int64_t(topBitSet) >> 63); // expect sign-extending which will set all bits.

    outputBuffer[0] = topBitSet;
    outputBuffer[1] = bottomBitSet;
    outputBuffer[2] = allBitsSet;
}
