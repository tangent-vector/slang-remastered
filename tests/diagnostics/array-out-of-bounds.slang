// array-out-of-bounds.slang

// Test that out-of-bounds array access with constant indices generates an error

//TEST:SIMPLE(diag=CHECK): -target spirv -entry computeMain -stage compute

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : int[3];
    a[0] = 10;
    a[1] = 20;
    a[2] = 30;

    // Valid access - should be fine
    outputBuffer[0] = a[0];
    outputBuffer[1] = a[2];

    // Invalid access - index 3 is out of bounds for array of size 3
    outputBuffer[2] = a[3];
//CHECK:               ^ array index out of bounds
//CHECK:               ^ array index '3' is out of bounds for array of size '3'.

    // Invalid access - negative index
    outputBuffer[3] = a[-1];
//CHECK:               ^ array index out of bounds
//CHECK:               ^ array index '-1' is out of bounds for array of size '3'.
}