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

    var c : bool = and(K, K);

    var K1 : bool1 = K;
    var K2 : bool2 = bool2(K);
    var K3 : bool3 = bool3(K);
    var K4 : bool4 = bool4(K);

    var k : bool1 = and(K, K);
    var n : bool2 = and(K, K);
    var q : bool3 = and(K, K);
    var t : bool4 = and(K, K);

    k = !and(k, false);
    n = bool2(!and(n, false));
    q = bool3(!and(q, false));
    t = bool4(!and(t, false));

    outputBuffer[tid] = uint(all(k) && all(n) && all(q) && all(t));
}
