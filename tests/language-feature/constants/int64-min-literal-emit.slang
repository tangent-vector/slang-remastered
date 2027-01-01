//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-output-using-type

// The most negative int64_t is written as `(-9223372036854775807LL - 1LL)`, not as
// `-9223372036854775808LL`: the latter negates a literal that does not fit in a `long long`,
// which Apple's Metal compiler and clang warn about (-Wconstant-conversion /
// "integer literal is too large to be represented in a signed integer type").

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=8):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int64_t>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // CHECK-NOT: 9223372036854775808
    // CHECK: (-9223372036854775807LL - 1LL)
    outputBuffer[0] = -9223372036854775807LL - 1;
    outputBuffer[1] = outputBuffer[0] + 1;
}

// BUF: type: int64_t
// BUF-NEXT: -9223372036854775808
// BUF-NEXT: -9223372036854775807
