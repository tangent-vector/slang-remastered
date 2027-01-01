//TEST:COMPARE_COMPUTE(targets=vk,filecheck-buffer=CHECK):-output-using-type

// GitHub issue #13985: a `uint64_t` loop whose bound is above INT64_MAX was reported as running
// zero times and removed. Each loop below runs until its `break` after 3 iterations.

//TEST_INPUT:ubuffer(data=[3 0 0], stride=4):out,name=outBuf
param outBuf : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var n : uint = 0;
    for (var i : uint64_t = 0; i < 0xFFFFFFFFFFFFFFFFull; i++)
    {
        n++;
        if (n == outBuf[0])
            break;
    }
    outBuf[1] = n;

    var m : uint = 0;
    for (var j : uint64_t = 5; j < 0x8000000000000000ull; j++)
    {
        m++;
        if (m == outBuf[0])
            break;
    }
    outBuf[2] = m;
}
// CHECK: 3
// CHECK-NEXT: 3
// CHECK-NEXT: 3
