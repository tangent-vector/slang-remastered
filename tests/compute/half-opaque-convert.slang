//TEST:COMPARE_COMPUTE(targets=vk):-render-features half
//TEST:COMPARE_COMPUTE(targets=vk):


// The following test shows if half can be processed as an opaque type. This means
// it can be copied, and converted to and from float types, but nothing else.
// No maths, no swizzling.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;

    var a : float = (1.0f / 2.0f) * tid.x;

    // Convert into half
    var ha : half = f32tof16_(a);
    // Convert back to float
    var fa : float = f16tof32(ha);

    // Write it out
    outputBuffer[tid] = fa;
}
