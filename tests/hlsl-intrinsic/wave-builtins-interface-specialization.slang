//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):
// TODO(#13967): Remove `no-downstream-validation` when slang-test uses a newer Tint.
// The bundled Tint (Dawn 2024-09) does not know `@builtin(num_subgroups)`.
// Keep DX11 explicit so slang-test does not synthesize a runtime clone for
// wave intrinsics that require SM6-era support.
// Keep LLVM explicit so slang-test does not synthesize an LLVM runtime clone
// for GPU subgroup builtins.

// Regression test for global-varying builtins that are exposed by generic
// interface specialization after the early global-varying translation pass.

//TEST_INPUT:ubuffer(stride=4, count=64):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

interface IWaveValue
{
    func getValue() -> uint;
}

struct WaveValue : IWaveValue
{
    func getValue() -> uint
    {
        return WaveGetLaneIndex() + WaveGetWaveIndex() * WaveGetLaneCount();
    }
}

// WGSL-DAG: enable subgroups;
// WGSL-DAG: @builtin(subgroup_invocation_id)
// WGSL-DAG: @builtin(subgroup_id)

func getGenericWaveValue<T: IWaveValue>(value : T) -> uint
{
    return value.getValue();
}

[shader("compute")]
[numthreads(64, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var value : WaveValue;
    var expected : uint = dispatchThreadID.x;
    outputBuffer[expected] = uint(getGenericWaveValue<WaveValue>(value) == expected ? 1 : 0);
    // CHECK-COUNT-64: 1
}
