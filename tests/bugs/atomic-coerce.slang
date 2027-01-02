//TEST:COMPARE_COMPUTE(targets=all):-shaderobj
// Not supported in WGSL: Use of traditional atomics intrinsics (InterlockedXXX functions)

//TEST_INPUT:ubuffer(data=[0 0 0 0 ], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

@Group var gs_values : uint[2];

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var index : int = int(dispatchThreadID.x);

    // Initialize first
    if (index < 2)
    {
        gs_values[index] = 2;
    }

    GroupMemoryBarrierWithGroupSync();

    // NOTE! We have to cast to uint, to make atomic work
    InterlockedAdd(gs_values[index & 1], uint(index * index));

    outputBuffer[index] = int(gs_values[index & 1]);
}
