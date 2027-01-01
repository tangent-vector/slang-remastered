//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Test that writing to swizzles of vector swizzles works correctly

// CHECK: 2.0
// CHECK-NEXT: 1.0
// CHECK-NEXT: 0.0
// CHECK-NEXT: 9.0

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("GroupIndex")] tid : uint)
{
    var a : float4 = float4(0);

    a.zw.y = 9.0;
    a.xyzw.yx = float2(1.0, 2.0);

    // a = (2.0, 1.0, 0.0, 9.0)

    outputBuffer[tid] = a[tid];
}
