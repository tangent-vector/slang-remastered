//TEST:COMPARE_COMPUTE(targets=vk,filecheck-buffer=CHECK):-output-using-type

// Test that IR SCCP folds an integer-to-floating-point conversion in the source integer type
// (gh-14833). `IRIntLit` stores a `uint64_t` with the top bit set as a negative `IRIntegerValue`,
// and the fold used to convert that stored value as signed, so `float(0xFFFFFFFFFFFFFFFFull)`
// folded to -1.0. A folded conversion must give the same value as the conversion at run time.
//
// Outputs 0, 1, 2 and 4 are unsigned conversions that SCCP folds. Output 3 converts the same
// `uint64_t` value at run time, as the reference. Outputs 5 and 6 fold negative `int64_t`
// constants, which take the signed branch of the fold.

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

@Compile let kFromConst : float = float(0xFFFFFFFFFFFFFFFFull);

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var zero : float = outputBuffer[0];
    var x : uint64_t = 0xFFFFFFFFFFFFFFFFull;
    var y : uint64_t = x + uint64_t(zero); // not a compile-time constant
    var topBit : uint64_t = 0x8000000000000000ull;
    var negative : int64_t = -5000000000ll;
    var signedTopBit : int64_t = int64_t(0x8000000000000000ull);

    outputBuffer[0] = float(x);                 // folded by SCCP
    outputBuffer[1] = float(double(x) / 1e19L); // folded by SCCP, through double
    outputBuffer[2] = kFromConst;               // static const initializer
    outputBuffer[3] = float(y);                 // computed at run time
    outputBuffer[4] = float(topBit);            // folded by SCCP, only the top bit set
    outputBuffer[5] = float(negative);          // folded by SCCP, negative int64_t
    outputBuffer[6] = float(signedTopBit);      // folded by SCCP, INT64_MIN
}

// CHECK: float
// CHECK-NEXT: {{^}}18446744073709551616.000000{{$}}
// CHECK-NEXT: {{^}}1.844674{{$}}
// CHECK-NEXT: {{^}}18446744073709551616.000000{{$}}
// CHECK-NEXT: {{^}}18446744073709551616.000000{{$}}
// CHECK-NEXT: {{^}}9223372036854775808.000000{{$}}
// CHECK-NEXT: {{^}}-5000000000.000000{{$}}
// CHECK-NEXT: {{^}}-9223372036854775808.000000{{$}}
