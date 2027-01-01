// Check that extracting the sampler from one never-written combined texture-sampler both as a
// `SamplerState` and as a `SamplerComparisonState` yields a value of each type, rather than one
// value of the first type passed where the other is expected. Direct SPIR-V expands the combined
// value into a texture and a `SamplerState`, so the comparison sampler is the case that needs a
// value of its own type. Each call is then specialized to an undefined sampler of its parameter's
// type, and the sample through it is removed.

//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage compute -validate-ir
//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage compute -validate-ir -O0

// CHECK: %main = OpFunction
// CHECK: OpFunctionCall %float %sampleWith{{$}}
// CHECK: OpFunctionCall %float %compareWith{{$}}
// CHECK: OpFunctionEnd

param tex : Texture2D<float>;
param outputBuffer : RWStructuredBuffer<float>;

[noinline]
func sampleWith(s : SamplerState) -> float
{
    return tex.SampleLevel(s, float2(0), 0);
}

[noinline]
func compareWith(s : SamplerComparisonState) -> float
{
    return tex.SampleCmpLevelZero(s, float2(0), 0);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    var combined : Sampler2D<float>;
    outputBuffer[0] = sampleWith(combined.__getSampler());
    outputBuffer[1] = compareWith(combined.__getComparisonSampler());
}
