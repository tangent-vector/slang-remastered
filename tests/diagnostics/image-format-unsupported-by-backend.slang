//TEST:SIMPLE(filecheck=CHECK_SPIRV): -target spirv

// CHECK_SPIRV: warning{{.*}}Image format 'bgra8' is not explicitly supported by the SPIRV backend
// CHECK_GLSL: warning{{.*}}Image format 'bgra8' is not explicitly supported by the GLSL backend
[format("bgra8")]
param outputTexture : RWTexture2D<float4>;

// CHECK_WGSL: warning{{.*}}Image format 'rg8' is not explicitly supported by the WGSL backend
[format("rg8")]
param outputTexture2 : RWTexture2D<float4>;

[shader("compute")]
[numthreads(8, 8, 1)]
entry_point main([SystemValue("DispatchThreadID")] threadID : uint3)
{
    outputTexture[threadID.xy] = float4(1.0, 1.0, 1.0, 1.0);
    outputTexture2[threadID.xy] = float4(1.0, 1.0, 1.0, 1.0);
}
