//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(10, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : uint = dispatchThreadID.x;

    if (idx < 5) {
        // Test unsigned values
        var testValues : uint[5] = uint[5](0, 1, 2, 4, 8);
        var value : uint = testValues[idx];
        var result : uint = firstbitlow(value);
        outputBuffer[idx] = result;
    } else {
        // Test signed values
        var testValues : int[5] = int[5](-1, -2, -4, -8, 0); // 0xFFFFFFFF, 0xFFFFFFFE, 0xFFFFFFFC, 0xFFFFFFF8, 0
        var value : int = testValues[idx - 5];
        var result : uint = firstbitlow(value);
        outputBuffer[idx] = result;
    }
}

// CHECK: FFFFFFFF
// CHECK: 0
// CHECK: 1
// CHECK: 2
// CHECK: 3
// CHECK: 0
// CHECK: 1
// CHECK: 2
// CHECK: 3
// CHECK: FFFFFFFF
