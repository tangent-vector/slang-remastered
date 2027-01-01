//TEST:SIMPLE(filecheck=CHECK):-target spirv-assembly -entry main -stage fragment

// CHECK: OpDecorate %{{.*}} BuiltIn BaryCoordKHR

[shader("fragment")]
entry_point main([SystemValue("Barycentrics")] bary : float3, [SystemValue("Target")] result : out float4)
{
    { result = float4(bary, 0); return; }
}
