//TEST:SIMPLE(filecheck=CHECK-SPIRV): -target spirv -stage fragment -entry main

// Test for SV_VulkanSamplePosition support

// CHECK-SPIRV: OpCapability SampleRateShading
// CHECK-SPIRV-DAG: OpDecorate {{.*}} BuiltIn SamplePosition
// CHECK-GLSL-DAG: gl_SamplePosition

import glsl;

struct FragmentInput
{
    [SystemValue("VulkanSamplePosition")] var samplePosition : float2;
}

[shader("fragment")]
entry_point main(input : FragmentInput, [SystemValue("Target")] result : out float4)
{
    { result = float4(input.samplePosition.x, gl_SamplePosition.y, 0.0, 1.0); return; }
}