
//TEST:SIMPLE(filecheck=SPIRV): -stage fragment -entry main -target spirv

// SPIRV: OpMemberDecorate %{{.*}} 0 Offset 0
// SPIRV: OpMemberDecorate %{{.*}} 1 Offset 16
// SPIRV: OpMemberDecorate %{{.*}} 2 Offset 28

param v0 : float3;
param v1 : float3;
param v2 : float;



[shader("fragment")]
entry_point main([SystemValue("Target")] result : out float4)
{
    { result = float4(v2); return; }
}
