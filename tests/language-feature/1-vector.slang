//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[1 2 3 4], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// CHECK:      0
// CHECK-NEXT: 1
// CHECK-NEXT: 2
// CHECK-NEXT: 3

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var i : vector<int,1> = vector<int,1>(dispatchThreadID.x);
    outputBuffer[i.x] = i.x;
}
