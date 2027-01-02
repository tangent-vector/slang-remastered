// This is similar to wave-lane-at.slang but tests more limited supported types for vk.
// We have this 'simple' test, because we can't do matrix (or imat) operations on GLSL/Vk target

//TEST:COMPARE_COMPUTE(targets=vk):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// `The input lane index must be uniform across the wave.`.
// The same restriction applies to glsl/SPIR-V 1.5
// So we are going to use the input buffer to achieve this.

//TEST_INPUT:ubuffer(data=[1 2 3 0], stride=4):name inputBuffer
param inputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var mask : WaveMask = 0xf;

    var idx : int = int(dispatchThreadID.x);

    var value : int = 0;

    for (var i : int = 0; i < 4; ++i)
    {
        // Scalar

        // The landId is 'dynamic' but it also uniform across the wave (as required by spec)
        let laneId : int = inputBuffer[i];

        value += WaveMaskReadLaneAt(mask, idx, laneId);

        // vector

        {
            var v : float2 = float2(float(idx + 1), float(idx + 2));
            var readValue : float2 = WaveMaskReadLaneAt(mask, v, (laneId + 1) & 3);

            value += int(readValue[0] + readValue[1]);
        }
    }

    outputBuffer[idx] = value;
}
