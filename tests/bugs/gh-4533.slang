//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

// CHECK:      0
// CHECK-NEXT: 1
// CHECK-NEXT: 1
// CHECK-NEXT: 1

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("GroupIndex")] tid : uint)
{
    var k : vector<float,1> = float1(tid);
    outputBuffer[tid] = uint(all(k) && any(k) && bool(asint(k)) && bool(asuint(k)) && bool(sign(k)));
}
