//TEST:SIMPLE(filecheck=CHECK_SPIRV): -stage fragment -entry fragmentMain -target spirv -profile spirv_1_3

// We currently do not have GLSL profiles, pass in SPIRV profile instead. We need
// to pass in a profile parameter to emit the warning.

// CHECK_SPIRV: warning[E41012]
// CHECK_SPIRV: 'spvImageGatherExtended'
// CHECK_GLSL: warning[E41012]
// CHECK_GLSL: 'GLSL_150 + GL_ARB_texture_gather'
[shader("fragment")]
entry_point fragmentMain([SystemValue("Position")] pos : float2, foo : Sampler2D<float>, [SystemValue("Target")] result : out float4)
{
    { result = foo.Gather(uint2(pos)); return; }
}

