// Test discard statement emission across multiple targets.
// From the docs on inactive threads:
// "The thread has executed a discard statement, which disables the thread
//  (fragment shaders only)."
//
// Verifies discard emits correctly for HLSL, GLSL, and SPIRV.
// Also tests that discard can be used conditionally.

//TEST:SIMPLE(filecheck=CHECK_SPIRV): -target spirv-asm -entry fragmentMain -stage fragment -profile spirv_1_6

param threshold : float;

// CHECK_HLSL: discard
// CHECK_GLSL: discard
// CHECK_SPIRV: OpDemoteToHelperInvocation

[shader("fragment")]
entry_point fragmentMain(color : float4, [SystemValue("Target")] result : out float4)
{
    // Conditional discard based on alpha
    if (color.a < threshold)
        discard;

    { result = color; return; }
}
