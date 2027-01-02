//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

// CHECK:      1
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("GroupIndex")] tid : uint)
{
    var K : bool = bool(outputBuffer[tid]);

    var c : bool = or(K, K);

    var K1 : bool1 = K;
    var K2 : bool2 = bool2(K);
    var K3 : bool3 = bool3(K);
    var K4 : bool4 = bool4(K);

    var k : bool1 = or(K, K);
    var n : bool2 = or(K, K);
    var q : bool3 = or(K, K);
    var t : bool4 = or(K, K);

    k = or(k, true);
    n = or(n, true);
    q = or(q, true);
    t = or(t, true);

    outputBuffer[tid] = uint(all(k) && all(n) && all(q) && all(t));
}
