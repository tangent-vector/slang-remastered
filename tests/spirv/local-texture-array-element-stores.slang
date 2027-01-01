//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -validate-ir
//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -O0 -validate-ir
//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -minimum-slang-optimization -validate-ir

// Each sample must read the texture stored at its index, even across the other sample.
// SPIRV: [[A:%[a-zA-Z0-9_]+]] = OpLoad {{%[a-zA-Z0-9_]+}} %texA
// SPIRV: [[SA:%[a-zA-Z0-9_]+]] = OpSampledImage {{%[a-zA-Z0-9_]+}} [[A]]
// SPIRV: [[SAMPLEA:%[a-zA-Z0-9_]+]] = OpImageSampleExplicitLod {{%[a-zA-Z0-9_]+}} [[SA]]
// SPIRV: [[A0:%[a-zA-Z0-9_]+]] = OpCompositeExtract %float [[SAMPLEA]] 0
// SPIRV: [[B:%[a-zA-Z0-9_]+]] = OpLoad {{%[a-zA-Z0-9_]+}} %texB
// SPIRV: [[SB:%[a-zA-Z0-9_]+]] = OpSampledImage {{%[a-zA-Z0-9_]+}} [[B]]
// SPIRV: [[SAMPLEB:%[a-zA-Z0-9_]+]] = OpImageSampleExplicitLod {{%[a-zA-Z0-9_]+}} [[SB]]
// SPIRV: [[B0:%[a-zA-Z0-9_]+]] = OpCompositeExtract %float [[SAMPLEB]] 0
// SPIRV: OpFSub %float [[A0]] [[B0]]

param texA : Texture2D<float>;
param texB : Texture2D<float>;
param s : SamplerState;
param outBuf : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    var t : Texture2D<float>[2];
    t[0] = texA;
    t[1] = texB;
    outBuf[0] = t[0].SampleLevel(s, 0, 0) - t[1].SampleLevel(s, 0, 0);
}
