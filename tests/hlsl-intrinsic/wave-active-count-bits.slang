//TEST:COMPARE_COMPUTE(targets=vk):-render-feature hardware-device

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
RWStructuredBuffer<int> outputBuffer;

[numthreads(8, 1, 1)]
void computeMain(uint3 dispatchThreadID : SV_DispatchThreadID)
{
    int idx = int(dispatchThreadID.x);

    outputBuffer[idx] = int(WaveActiveCountBits(bool(idx & 5)));
}
