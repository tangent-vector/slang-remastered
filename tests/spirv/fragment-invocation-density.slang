//TEST:SIMPLE(filecheck=CHECK-SPIRV): -target spirv -stage fragment -entry main

// Test for SPV_EXT_fragment_invocation_density support (SV_FragSize and SV_FragInvocationCount)

struct FragmentInput
{
    [SystemValue("FragSize")] var fragmentSize : int2;
    [SystemValue("FragInvocationCount")] var invocationsPerPixel : int;
}

[shader("fragment")]
entry_point main(input : FragmentInput, [SystemValue("Target")] result : out float4)
{
    // CHECK-SPIRV: OpCapability FragmentDensityEXT
    // CHECK-SPIRV: OpExtension "SPV_EXT_fragment_invocation_density"
    // CHECK-SPIRV-DAG: OpDecorate {{.*}} BuiltIn FragSizeEXT
    // CHECK-SPIRV-DAG: OpDecorate {{.*}} BuiltIn FragInvocationCountEXT

    // CHECK-GLSL: #extension GL_EXT_fragment_invocation_density : require
    // CHECK-GLSL-DAG: gl_FragSizeEXT
    // CHECK-GLSL-DAG: gl_FragInvocationCountEXT

    { result = float4(float(input.fragmentSize.x), float(input.fragmentSize.y), float(input.invocationsPerPixel), 1.0); return; }
}