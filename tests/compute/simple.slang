//TEST:COMPARE_COMPUTE(targets=all):

// CHECK:      0
// CHECK-NEXT: 3F800000
// CHECK-NEXT: 40000000
// CHECK-NEXT: 40400000

// This is a basic test for Slang compute shader.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[dispatchThreadID.x] = float(dispatchThreadID.x);
}
