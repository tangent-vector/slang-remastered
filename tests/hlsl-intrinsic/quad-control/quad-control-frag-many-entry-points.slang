//TEST:SIMPLE(filecheck=CHECK_SPIRV): -target spirv -fvk-use-entrypoint-name

// 
// Check that SPIRV quad control execution modes and GLSL layout/attribute decorations are only 
// set on entry points that contain quad control functions and/or quad control decorations.
//

param colorTexture1 : Texture2D;
param samplerState : SamplerState;

struct FragmentInput {
    var uv : float2;
}

func getFragColor(uv : float2) -> float4 {
    var fragColor : float4 = float4(1.0, 1.0, 1.0, 1.0);
    var nonUniformCondition : bool = uv.x > 0.5;

    if (QuadAny(nonUniformCondition)) {
        var color : float4 = colorTexture1.Sample(samplerState, uv);
        if (nonUniformCondition) {
            fragColor = color;
        }
    }

    return fragColor;
}

// CHECK_SPIRV: OpExtension "SPV_KHR_maximal_reconvergence"
// CHECK_SPIRV: OpExecutionMode %fragmentMain1 MaximallyReconvergesKHR
// CHECK_SPIRV: OpExecutionMode %fragmentMain1 QuadDerivativesKHR
// CHECK_GLSL: layout(quad_derivatives) in
// CHECK_GLSL: [maximally_reconverges]
[shader("fragment")]
entry_point fragmentMain1(input : FragmentInput, [SystemValue("Target")] result : out float4)
{
    var nonUniformCondition : bool = input.uv.x > 0.5;

    var fragColor : float4 = float4(1.0, 1.0, 1.0, 1.0);

    if (QuadAny(nonUniformCondition)) {
        var color : float4 = colorTexture1.Sample(samplerState, input.uv);
        if (nonUniformCondition) {
            fragColor = color;
        }
    }

    { result = fragColor; return; }
}

// CHECK_SPIRV-NOT: OpExecutionMode %fragmentMain2 QuadDerivativesKHR
// CHECK_SPIRV: OpExecutionMode %fragmentMain2 MaximallyReconvergesKHR
// CHECK_GLSL-NOT: layout(quad_derivatives) in
// CHECK_GLSL: [maximally_reconverges]
[MaximallyReconverges]
[shader("fragment")]
entry_point fragmentMain2(input : FragmentInput, [SystemValue("Target")] result : out float4)
{
    { result = float4(1.0, 1.0, 1.0, 1.0); return; }
}


// CHECK_SPIRV-NOT: OpExecutionMode %fragmentMain3 MaximallyReconvergesKHR
// CHECK_SPIRV-NOT: OpExecutionMode %fragmentMain3 QuadDerivativesKHR
// CHECK_SPIRV: OpExecutionMode %fragmentMain3 RequireFullQuadsKHR
// CHECK_GLSL-NOT: layout(quad_derivatives) in
// CHECK_GLSL: layout(full_quads) in
// CHECK_GLSL-NOT: [maximally_reconverges]
[RequireFullQuads]
[shader("fragment")]
entry_point fragmentMain3(input : FragmentInput, [SystemValue("Target")] result : out float4)
{
    { result = float4(1.0, 1.0, 1.0, 1.0); return; }
}

// CHECK_SPIRV: OpExecutionMode %fragmentMain4 MaximallyReconvergesKHR
// CHECK_SPIRV: OpExecutionMode %fragmentMain4 QuadDerivativesKHR
// CHECK_GLSL: layout(quad_derivatives) in
// CHECK_GLSL: [maximally_reconverges]
[shader("fragment")]
entry_point fragmentMain4(input : FragmentInput, [SystemValue("Target")] result : out float4)
{
    { result = getFragColor(input.uv); return; }
}

// CHECK_SPIRV-NOT: OpExecutionMode %fragmentMain5 MaximallyReconvergesKHR
// CHECK_SPIRV-NOT: OpExecutionMode %fragmentMain5 QuadDerivativesKHR
// CHECK_SPIRV-NOT: OpExecutionMode %fragmentMain5 RequireFullQuadsKHR
// CHECK_GLSL-NOT: layout(quad_derivatives) in
// CHECK_GLSL-NOT: layout(full_quads) in
// CHECK_GLSL-NOT: [maximally_reconverges]
[shader("fragment")]
entry_point fragmentMain5(input : FragmentInput, [SystemValue("Target")] result : out float4)
{
    { result = float4(1.0, 1.0, 1.0, 1.0); return; }
}
