// Test that we can translate textures whose element type is a small integer type to valid spirv.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT: RWTexture2D(format=R8Uint, size=4, content = one, mipMaps = 1):name g_Image
param g_Image : RWTexture2D<uint8_t>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int) {
    g_Image[id] = uint8_t(23);
    AllMemoryBarrier();
    // CHECK: 23
    outputBuffer[0] = g_Image[id];
}
