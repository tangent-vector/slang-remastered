//TEST:SIMPLE(filecheck=CHECK):-target spirv-assembly -entry main -stage fragment

// Verify that the integral subgroup input builtins used by WaveGetLaneIndex and
// WaveGetLaneCount receive the Flat decoration required for fragment shaders.

// CHECK-DAG: OpDecorate %SubgroupLocalInvocationId Flat
// CHECK-DAG: OpDecorate %SubgroupLocalInvocationId BuiltIn SubgroupLocalInvocationId
// CHECK-DAG: OpDecorate %SubgroupSize Flat
// CHECK-DAG: OpDecorate %SubgroupSize BuiltIn SubgroupSize

[shader("fragment")]
entry_point main([SystemValue("Target")] result : out float4)
{
    var laneId : uint = WaveGetLaneIndex();
    var laneCount : uint = WaveGetLaneCount();
    { result = float4(float(laneId), float(laneCount), 0, 1); return; }
}
