// atomic-float-byte-address-buffer.slang

//TEST:COMPARE_COMPUTE(targets=vk):-render-features atomic-float -output-using-type

// The test doesn't directly use this, but having this defined makes the 0 slot available if NVAPI is going to be used
// Only strictly necessary on the D3D11/D3D12 paths
//TEST_INPUT:ubuffer(data=[0 0 0 0 ], stride=4):name=nvapiBuffer
param nvapiBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[1.0 2.0 3.0 4.0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[1.0 2.0 3.0 4.0]):name=workBuffer
param workBuffer : RWByteAddressBuffer;

//TEST_INPUT:ubuffer(data=[0.7 0.5 0.2 0.6], stride=4):name=anotherBuffer
param anotherBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(16, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var idx : int = int((tid & 3) ^ (tid >> 2));

    //const float delta = anotherBuffer[idx & 3];

    var previousValue : float = 0;
    workBuffer.InterlockedAddF32((idx << 2), 1.0f, previousValue);
    //workBuffer.InterlockedAddF32((idx ^ 2) << 2, 2.0f + delta);

    // The sum of values in anotherBuffer should also be added
    //int anotherIdx = tid >> 2;
    //workBuffer.InterlockedAddF32(anotherIdx << 2, delta);

    GroupMemoryBarrierWithGroupSync();

    if (tid < 4)
    {
        outputBuffer[tid] = asfloat(workBuffer.Load(int(tid << 2)));
    }
}