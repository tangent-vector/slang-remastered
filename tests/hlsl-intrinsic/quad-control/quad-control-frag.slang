//TEST:SIMPLE(filecheck=CHECK_SPIRV): -entry fragmentMain -stage fragment -target spirv
// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3004: undeclared identifier 'QuadAny'

param colorTexture1 : Texture2D;
param colorTexture2 : Texture2D;
param samplerState : SamplerState;

struct FragmentInput {
    var uv : float2;
}

// CHECK_SPIRV: OpExecutionMode %fragmentMain MaximallyReconvergesKHR
// CHECK_SPIRV: OpExecutionMode %fragmentMain QuadDerivativesKHR
// CHECK_SPIRV: OpExecutionMode %fragmentMain RequireFullQuadsKHR
// CHECK_GLSL: layout(quad_derivatives) in
// CHECK_GLSL: layout(full_quads) in
// CHECK_GLSL: [maximally_reconverges]
[shader("fragment")]
[QuadDerivatives]
[RequireFullQuads]
entry_point fragmentMain(input : FragmentInput, [SystemValue("Target")] result : out float4)
{
    var nonUniformCondition1 : bool = input.uv.x > 0.5;
    var nonUniformCondition2 : bool = input.uv.y > 0.8;

    var fragColor : float4 = float4(1.0, 1.0, 1.0, 1.0);

    // CHECK_SPIRV: OpGroupNonUniformQuadAnyKHR
    // CHECK_GLSL: subgroupQuadAny
    // CHECK_HLSL: QuadAny
    // CHECK_METAL: quad_any
    if (QuadAny(nonUniformCondition1)) {
        var color : float4 = colorTexture1.Sample(samplerState, input.uv);
        if (nonUniformCondition1) {
            fragColor = color;
        }
    }

    // CHECK_SPIRV: OpGroupNonUniformQuadAllKHR
    // CHECK_GLSL: subgroupQuadAll
    // CHECK_HLSL: QuadAll
    // CHECK_METAL: quad_all
    if (QuadAll(nonUniformCondition2)) {
        var color : float4 = colorTexture2.Sample(samplerState, input.uv);
        if (nonUniformCondition2) {
            fragColor += color * 0.5;
        }
    }

    { result = fragColor; return; }
}

