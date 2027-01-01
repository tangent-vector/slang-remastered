//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

// Slang allows the type of system value semantics to differ from their
// "canonical" type - e.g. `uint8_t tid : SV_DispatchThreadID` is technically
// valid and refers to the first element in the underlying uint3 vector.

// TEST_INPUT: ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(2, 4, 1)]
entry_point computeMain(
    [SystemValue("GroupIndex")] ind : uint,
    [SystemValue("DispatchThreadID")] tid : vector<uint, 2>,
    [SystemValue("GroupThreadID")] localTid : int
){
    // CHECK: 0
    // CHECK-NEXT: 5
    // CHECK-NEXT: 8
    // CHECK-NEXT: D
    // CHECK-NEXT: 10
    // CHECK-NEXT: 15
    // CHECK-NEXT: 18
    // CHECK-NEXT: 1D
    outputBuffer[ind] = 4 * (tid.x + 2 * tid.y) + localTid;
}
