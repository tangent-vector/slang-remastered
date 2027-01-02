//TEST:SIMPLE(filecheck=SPV16): -target spirv -profile spirv_1_6
//TEST:SIMPLE(filecheck=SPV15): -target spirv -profile spirv_1_5
//TEST:SIMPLE(filecheck=SPV14): -target spirv -profile spirv_1_4+spvDemoteToHelperInvocationEXT

param a : int;

// Test that we translate `discard` to OpDemoateToHelperInvocation
// when targeting SPIRV 1.6, and to OpKill when targeting SPIRV 1.5.
// If the user explicitly specified spvDemoteToHelperInvocationEXT
// in the profile, we will also emit OpDemoteToHelperInvocation.

//SPV16: OpDemoteToHelperInvocation
//SPV15: OpKill
//SPV14: OpDemoteToHelperInvocation

[shader("fragment")]
entry_point frag([SystemValue("Target")] result : out float4)
{
    if (a == 0)
        discard;
    { result = float4(0); return; }
}