// Test using tuples in shader parameters.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[1 2 3 4], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT: set g_texture = new Tuple<Texture2D, SamplerState>{Texture2D(size=4, content=one), Sampler}
param g_texture : ConstantBuffer<Tuple<Texture2D, SamplerState>>;
//TEST_INPUT: set g_texture2 = new Tuple<Texture2D, SamplerState>{Texture2D(size=4, content=one), Sampler}
param g_texture2 : ConstantBuffer<Tuple<Texture2D, SamplerState>>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // CHECK: 4
    outputBuffer[0] = int(g_texture2._0.SampleLevel(g_texture._1, float2(0.0), 0).x);
}
