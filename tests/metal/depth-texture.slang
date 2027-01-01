//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):-output-using-type

//TEST_INPUT: Texture2D(size=4, format=D32Float, content = one):name texture
param texture : Texture2D;
//TEST_INPUT: Sampler(depthCompare):name sampler
param sampler : SamplerComparisonState;

//TEST_INPUT: ubuffer(data=[0], stride=1):out,name output
param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // METALLIB: sample_compare_depth_2d
    // BUF: 1.000000
    output[0] = texture.SampleCmpLevelZero(sampler, float2(0, 0), 0);
}
