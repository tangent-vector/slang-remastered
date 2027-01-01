//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type

// CHECK: type: int32_t
// CHECK-NEXT: 2
// CHECK-NEXT: 2
// CHECK-NEXT: 3
// CHECK-NEXT: 4

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // Create two CoopVec<int, 4> instances
    var vecA : CoopVec<int, 4> = CoopVec<int, 4>(1, 2, 3, 4);
    var vecB : CoopVec<int, 4> = CoopVec<int, 4>(2, 1, 2, 1);

    // This should now work correctly - no ambiguous overload error
    // The float overload should not be considered as a candidate
    var result : CoopVec<int, 4> = max(vecA, vecB);

    for(var i : int = 0; i < result.getCount(); ++i)
        outputBuffer[i] = result[i];
}
