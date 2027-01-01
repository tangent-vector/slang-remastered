// Quad-scoped wave operations: QuadReadAcrossX / Y / Diagonal and
// QuadReadLaneAt. These reduce across the fragment quad (2x2 group of
// fragments), distinct from full-wave reductions. The quad model is
// part of the execution model's wave/quad classification.

// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3004: undeclared identifier 'QuadReadAcrossX'
//TEST:SIMPLE(filecheck=CHECK_SPIRV): -target spirv-asm -stage fragment -entry fragmentMain

[shader("fragment")]
entry_point fragmentMain([SystemValue("Position")] pos : float4, [SystemValue("Target")] result : out float4)
{
    var v : float = pos.x;
    var ax : float = QuadReadAcrossX(v);
    var ay : float = QuadReadAcrossY(v);
    var ad : float = QuadReadAcrossDiagonal(v);
    var at0 : float = QuadReadLaneAt(v, 0u);
    { result = float4(ax, ay, ad, at0); return; }
}

// HLSL preserves the explicit intrinsics.
// CHECK_HLSL-DAG: QuadReadAcrossX
// CHECK_HLSL-DAG: QuadReadAcrossY
// CHECK_HLSL-DAG: QuadReadAcrossDiagonal
// CHECK_HLSL-DAG: QuadReadLaneAt

// GLSL emits subgroupQuad* variants from the quad subgroup extension.
// CHECK_GLSL-DAG: subgroupQuadSwapHorizontal
// CHECK_GLSL-DAG: subgroupQuadSwapVertical
// CHECK_GLSL-DAG: subgroupQuadSwapDiagonal
// CHECK_GLSL-DAG: subgroupQuadBroadcast

// SPIRV emits the OpGroupNonUniformQuad* opcodes.
// CHECK_SPIRV-DAG: OpGroupNonUniformQuadSwap
// CHECK_SPIRV-DAG: OpGroupNonUniformQuadBroadcast
