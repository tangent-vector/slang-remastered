// Check that a never-written combined texture-sampler passed whole to a function compiles on
// targets that do not build a combined value from a texture and a sampler. The C++ target lowers
// the combined value to a structure, GLSL keeps it as one `sampler2D`, and direct SPIR-V removes
// the sample through it.

// TODO(#15024): Remove `no-downstream-validation` when #15024 is fixed.
// The GLSL uses the undefined combined texture sampler `combined_1` without a declaration.
//TEST:SIMPLE(filecheck=SPIRV):-target spirv -entry main -stage compute
//TEST:SIMPLE(filecheck=SPIRV):-target spirv -entry main -stage compute -O0

// CPP: struct [[COMBINED:Sampler2D_[0-9]+]]
// CPP: [[COMBINED]] {{[A-Za-z0-9_]+}} = {};

// GLSL: sampleWith_0(sampler2D
// GLSL: sampleWith_0(

// SPIRV: OpEntryPoint
// SPIRV-NOT: OpTypeSampledImage

param outputBuffer : RWStructuredBuffer<float4>;

[noinline]
func sampleWith(combined : Sampler2D<float4>) -> float4
{
    return combined.SampleLevel(float2(0), 0);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main()
{
    var combined : Sampler2D<float4>;
    outputBuffer[0] = sampleWith(combined);
}
