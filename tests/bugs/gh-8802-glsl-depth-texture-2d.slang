//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=POSITIVE_RESULT):

// This is a minimal repro for issue 8802

//TEST_INPUT: ubuffer(data=[0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT: Texture2D(format=D32Float, size=4, content = zero):name texHandle
param texHandle : DepthTexture2D;

//TEST_INPUT: Sampler(depthCompare):name samplerComparisonState
param samplerComparisonState : SamplerComparisonState;

[shader("fragment")]
entry_point fragMain()
{
// POSITIVE-NOT: {{(error|warning).*}}:
// POSITIVE-NOT: {{(error|warning).*}}:
// POSITIVE-LABEL: main
// POSITIVE-NOT: {{(error|warning).*}}:

// Check that we get a properly constructed shadow sampler
// POSITIVE: textureLod(sampler2DShadow(texHandle{{[^,]*}},samplerComparisonState{{[^,)]*}}),
// POSITIVE-NOT: {{(error|warning).*}}:

    var ret : int = 0;
    ret = int((texHandle.SampleCmpLevelZero(samplerComparisonState, float2(0, 0), float(0))).x);
    outputBuffer[0] = 0x12345 + ret;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain()
{
    var ret : int = 0;
    ret = int((texHandle.SampleCmpLevelZero(samplerComparisonState, float2(0, 0), float(0))).x);
    outputBuffer[0] = 0x12345 + ret;
}
// POSITIVE_RESULT: 12345
