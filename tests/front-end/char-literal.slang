//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

// Test that char literals work as expected.

// CHECK: 48
// CHECK-NEXT: 65
// CHECK-NEXT: 6C
// CHECK-NEXT: 6C
// CHECK-NEXT: 6F
// CHECK-NEXT: 4E16
// CHECK-NEXT: 754C
// CHECK-NEXT: A
// CHECK-NEXT: FF
// CHECK-NEXT: ABCD
// CHECK-NEXT: 12345678

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = 'H';
    outputBuffer[1] = 'e';
    outputBuffer[2] = 'l';
    outputBuffer[3] = 'l';
    outputBuffer[4] = 'o';
    outputBuffer[5] = '世';
    outputBuffer[6] = '界';
    outputBuffer[7] = '\n';
    outputBuffer[8] = '\377';
    outputBuffer[9] = '\uabcd';
    outputBuffer[10] = '\U12345678';
}
