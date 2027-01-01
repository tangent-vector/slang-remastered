//TEST:SIMPLE(filecheck=CHECK_SPV):-target spirv -entry computeMain -stage compute
//TEST:SIMPLE(filecheck=CHECK_SPV):-target spirv -entry computeMain -stage compute
// TODO(#13861): Remove `no-downstream-validation` when slang-test uses a newer Tint.
// The bundled Tint (Dawn 2024-09) does not know that `subgroupExclusiveAdd` on `f16` needs only `enable subgroups;`.

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// CHECK_WGSL: enable f16;
// CHECK_WGSL-NOT: subgroups_f16
// CHECK_WGSL: enable subgroups;
// CHECK_WGSL-NOT: subgroups_f16

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(dispatchThreadID.x);

    var v1 : half2 = half2(1.0h, half(1 << idx));

    // CHECK_SPV: OpGroupNonUniformFAdd
    // CHECK_WGSL: subgroupExclusiveAdd
    // CHECK_METAL: simd_prefix_exclusive_sum
    // CHECK_CUDA: _wavePrefixSumMultiple
    var r1 : float2 = WavePrefixSum(v1);

    outputBuffer[idx] = int(r1.x);
}
