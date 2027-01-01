//TEST:COMPARE_COMPUTE(targets=vk):-render-feature hardware-device

//TEST_INPUT:ubuffer(data=[0 0 0 0  0 0 0 0  0 0 0 0  0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[3 10 2 -1  4 53 4 6  1 2 3 4  7 5 3 1], stride=4):name inputBuffer
param inputBuffer : RWStructuredBuffer<int>;

@Group var sharedMem : int[32];

func exclusivePrefixSum(mask : WaveMask, index : int, waveLaneId : int, originalValue : int, elementCount : int) -> int
{
    var localMask : WaveMask = WaveMaskBallot(mask, index < elementCount);

    sharedMem[index] = 0;

    if(waveLaneId < elementCount)
    {
        var temp : int = 0;
        var val : int = originalValue;

        for(var i : int = 1; i < elementCount; i += i)
        {
            var temp : int = WaveMaskShuffle(localMask, val, waveLaneId - i);
            if(waveLaneId >= i)
            {
                val += temp;
            }
        }

        // Make it an exclusive prefix sum
        val -= originalValue;

        // Write to shared memory
        sharedMem[index] = val;
        return val;
    }

    return 0;
}

// It matters how kernels with WaveMask intrinsics are launched(!).
// TODO(JS):
// If I launch with an numthreads amount that is not the size of the Wave on the device, then some
// lanes will not be executing at startup, and the kernel will have to know that is the case.
// This works currently though because the mask is only used
// on CUDA, and it's Wave size is 32.
[shader("compute")]
[numthreads(32, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // Assumes all threads in the Wave are active at start.
    var waveMask : WaveMask = ~WaveMask(0);

    var index : int = int(dispatchThreadID.x);
    let waveLaneId : int = int(WaveGetLaneIndex());

    let value : int = inputBuffer[index];
    let elementCount : int = 9;

    exclusivePrefixSum(waveMask, index, waveLaneId, value, elementCount);

    // We don't read from any other lane, so we don't actually need any sync
    //WaveMaskSharedSync(waveMask);

    // It returns the result, but we are going to read from shared memory, to check that aspect worked
    var prefixValue : int = sharedMem[index];

    outputBuffer[index] = prefixValue;
}