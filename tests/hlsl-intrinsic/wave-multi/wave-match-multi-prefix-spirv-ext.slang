// The partitioned subgroup operations (WaveMatch, WaveMaskMatch and the WaveMulti* reductions and
// scans) declare SPV_EXT_shader_subgroup_partitioned by default and
// SPV_NV_shader_subgroup_partitioned when the target requests spvGroupNonUniformPartitionedNV.
// The two extensions define the same opcodes, operands and capability, and the disassembler prints
// the EXT spelling of each in both cases, so only the OpExtension line tells the runs apart.

//TEST:SIMPLE(filecheck=EXT): -target spirv-asm -stage compute -entry computeMain
//TEST:SIMPLE(filecheck=EXT): -target spirv-asm -stage compute -entry computeMain -capability spvGroupNonUniformPartitionedEXT
//TEST:SIMPLE(filecheck=NV): -target spirv-asm -stage compute -entry computeMain -capability spvGroupNonUniformPartitionedNV
// With -restrictive-capability-check, a target whose capabilities do not satisfy the intrinsics'
// requirements is an error (no implicit profile upgrade). These two runs check that
// spvGroupNonUniformPartitionedEXT satisfies the intrinsics' requirements, and that so does
// spvGroupNonUniformPartitionedNV because it implies the EXT atom. The ballot and arithmetic
// capabilities are needed by both runs.
//TEST:SIMPLE(filecheck=EXT): -target spirv-asm -stage compute -entry computeMain -capability spvGroupNonUniformBallot -capability spvGroupNonUniformArithmetic -capability spvGroupNonUniformPartitionedEXT -restrictive-capability-check
//TEST:SIMPLE(filecheck=NV): -target spirv-asm -stage compute -entry computeMain -capability spvGroupNonUniformBallot -capability spvGroupNonUniformArithmetic -capability spvGroupNonUniformPartitionedNV -restrictive-capability-check

// NV-NOT: SPV_EXT_shader_subgroup_partitioned
// NV: OpCapability GroupNonUniformPartitionedEXT
// NV-NOT: SPV_EXT_shader_subgroup_partitioned
// NV: OpExtension "SPV_NV_shader_subgroup_partitioned"
// NV-NOT: SPV_EXT_shader_subgroup_partitioned
// NV: OpGroupNonUniformPartitionEXT
// NV: OpGroupNonUniformIAdd {{.*}} PartitionedReduceEXT
// NV: OpGroupNonUniformIAdd {{.*}} PartitionedExclusiveScanEXT

// EXT-NOT: SPV_NV_shader_subgroup_partitioned
// EXT: OpCapability GroupNonUniformPartitionedEXT
// EXT-NOT: SPV_NV_shader_subgroup_partitioned
// EXT: OpExtension "SPV_EXT_shader_subgroup_partitioned"
// EXT-NOT: SPV_NV_shader_subgroup_partitioned
// EXT: OpGroupNonUniformPartitionEXT
// EXT: OpGroupNonUniformIAdd {{.*}} PartitionedReduceEXT
// EXT: OpGroupNonUniformIAdd {{.*}} PartitionedExclusiveScanEXT

param outputBuffer : RWStructuredBuffer<uint4>;

[shader("compute")]
[numthreads(32, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let index : uint = dispatchThreadID.x;
    let partition : uint4 = WaveMatch(index & 3);
    let sum : uint = WaveMultiSum(index, partition);
    let prefix : uint = WaveMultiPrefixSum(index, partition);
    let vectorPartition : uint4 = WaveMatch(float2(float(index & 1), 1.0));
    outputBuffer[index] = partition + vectorPartition +
                          uint4(sum, prefix, WaveMaskMatch(0, index), WaveMaskMatch(0, float2(float(index), 1.0)));
}
