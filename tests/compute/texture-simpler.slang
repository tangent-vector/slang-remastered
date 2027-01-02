//TEST:COMPARE_COMPUTE(targets=all):-output-using-type
//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type -render-feature hardware-device
// Not supported in LLVM: textures are not currently available

//TEST_INPUT: Texture2D(size=4, content = one):name t2D
param t2D : Texture2D<float>;
//TEST_INPUT: Sampler:name samplerState
param samplerState : SamplerState;

//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("GroupIndex")] i : uint)
{
    var u : float = float(i) * 0.25;
    outputBuffer[i] = t2D.SampleLevel(samplerState, float2(u, u), 0);
}
