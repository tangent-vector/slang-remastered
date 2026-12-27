//TEST:COMPARE_COMPUTE(targets=vk):-render-feature hardware-device
//TEST:SIMPLE(filecheck=METAL): -target metal -stage compute -entry computeMain

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
RWStructuredBuffer<int> outputBuffer;

[numthreads(8, 1, 1)]
void computeMain(uint3 dispatchThreadID : SV_DispatchThreadID)
{
    int idx = int(dispatchThreadID.x);

    // METAL: simd_prefix_exclusive_sum((uint)
    outputBuffer[idx] = int(WavePrefixCountBits(bool(idx & 5)));
}

