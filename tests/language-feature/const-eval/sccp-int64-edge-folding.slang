//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type

// IR SCCP folds a cast of a floating-point constant to an integer type and the negation of an
// integer constant, both in `static const` initializers, which are lowered to global constants,
// and in function bodies. Two of these folds used to be undefined behavior in the compiler:
//
// - converting 2^63 with `(IRIntegerValue)` overflows `int64_t`, although the value fits in
//   `uint64_t`;
// - negating `INT64_MIN` overflows `int64_t`.
//
// SCCP now converts a float with a range check against the destination type, and negates in
// `uint64_t`. The sanitizer CI job reports any remaining undefined behavior on these paths.

//TEST_INPUT:ubuffer(stride=8, count=4):out,name=outBuf
param outBuf : RWStructuredBuffer<uint64_t>;

@Compile let kTopBitFromFloat : uint64_t = uint64_t(9223372036854775808.0);
@Compile let kNegatedMin : int64_t = -int64_t(0x8000000000000000ull);

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outBuf[0] = kTopBitFromFloat;
    outBuf[1] = uint64_t(kNegatedMin);

    var topBit : uint64_t = uint64_t(9223372036854775808.0);
    var minValue : int64_t = int64_t(0x8000000000000000ull);
    outBuf[2] = topBit;
    outBuf[3] = uint64_t(-minValue);
}

// CHECK: type: uint64_t
// CHECK-NEXT: {{^}}9223372036854775808{{$}}
// CHECK-NEXT: {{^}}9223372036854775808{{$}}
// CHECK-NEXT: {{^}}9223372036854775808{{$}}
// CHECK-NEXT: {{^}}9223372036854775808{{$}}
