// realtime-clock.slang

// TODO(JS):
// Disable FXC DX11/DX12 because currently FXC can't compile nvHLSLExtns.h

//TEST:COMPARE_COMPUTE(targets=vk):-render-feature realtime-clock -output-using-type

// The test doesn't directly use this, but having this defined makes the 0 slot available if NVAPI is going to be used
// Only strictly necessary on the D3D11/D3D12 paths
//TEST_INPUT:ubuffer(data=[0 0 0 0 ], stride=4):name=nvapiBuffer
param nvapiBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : uint = dispatchThreadID.x;

    var ticksLow : uint = getRealtimeClockLow();

    var ticks : uint2 = getRealtimeClock();

    outputBuffer[idx] = int(idx + ((ticksLow ^ ticks.x) ^ (ticks.x ^ ticksLow)));
}