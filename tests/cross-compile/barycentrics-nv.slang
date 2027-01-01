//TEST:SIMPLE(filecheck=CHECK): -target spirv-assembly -capability GL_NV_fragment_shader_barycentric -entry main -stage fragment

// CHECK: OpCapability FragmentBarycentricKHR
// CHECK: OpDecorate [[NAME:%[A-Za-z0-9_]+]] BuiltIn BaryCoordKHR
// CHECK: [[NAME]] = OpVariable {{.*}} Input
// CHECK: {{.*}} = OpLoad %v3float [[NAME]]

[shader("fragment")]
entry_point main([SystemValue("Barycentrics")] bary : float3, [SystemValue("Target")] result : out float4)
{
    { result = float4(bary, 0); return; }
}
