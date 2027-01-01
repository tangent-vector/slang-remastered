//TEST:COMPARE_COMPUTE(targets=all): -output-using-type

// Test that writing to swizzles of matrix swizzles works correctly

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("GroupIndex")] tid : uint)
{
    var m : float2x2 = float2x2(0);

    // 1 4
    // 3 2
    m._m00_m01_m10_m11.xwzy.wzyx.wzyx = float4(1,2,3,4);

    outputBuffer[tid] = m[tid/2][tid%2];
}
