//TEST:SIMPLE(diag=CHECK,exit-code=0):

param out : RWStructuredBuffer<uint64_t>;
[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    let topBitSet : uint64_t = 0x8000000000000000ull;
    let shifted : uint64_t = topBitSet >> 64;
//CHECK:                               ^^ target-defined value
//CHECK:                               ^^ the value of expression 9223372036854775808ULL >> 64 is target-defined.
    out[0] = shifted;
}
