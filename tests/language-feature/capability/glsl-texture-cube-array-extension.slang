// A cube array texture needs GL_ARB_texture_cube_map_array on GLSL versions before 4.00 (#8912).
// GLSL 4.00 includes the extension, so a profile of glsl_400 or higher needs no extension.

//TEST:SIMPLE(filecheck=CORE_400): -restrictive-capability-check -entry fragMain -stage fragment -target spirv -profile glsl_400

//BELOW_400: GL_ARB_texture_cube_map_array

// WITH_EXTENSION-NOT: {{(error|warning).*}}:
// WITH_EXTENSION-LABEL: main
// WITH_EXTENSION-NOT: {{(error|warning).*}}:

// CORE_400-NOT: {{(error|warning).*}}:
// CORE_400-LABEL: main
// CORE_400-NOT: {{(error|warning).*}}:

param outputBuffer : RWStructuredBuffer<int>;
param texHandle : TextureCubeArray<float4>;
param samplerState : SamplerState;

[shader("fragment")]
entry_point fragMain()
{
    outputBuffer[0] = int(texHandle.SampleLevel(samplerState, float4(0, 0, 0, 0), 0).x);
}
