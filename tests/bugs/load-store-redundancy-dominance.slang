//TEST:SIMPLE(filecheck=CHECK): -target spirv -stage vertex -entry main

// Regression test for SPIR-V dominance error with conditionally assigned variables.
// The load-store redundancy-removal pass saw that `result` is assigned from an immutable
// source inside the conditional, and tried to eliminate `result` by loading directly from
// the source. But the source pointer is only computed inside the conditional, so using it
// outside creates invalid SPIR-V.

struct Constants
{
    var value : float3;
}

param g_constants : ConstantBuffer<Constants>;

// The source pointer and load stay on the defining branch. The merged value
// uses a native phi, so the source pointer is not needed outside that branch.
// CHECK: OpBranchConditional {{%[A-Za-z0-9_]+}} [[DEFINED:%[A-Za-z0-9_]+]] {{%[A-Za-z0-9_]+}}
// CHECK: [[DEFINED]] = OpLabel
// CHECK: [[SOURCE:%[A-Za-z0-9_]+]] = OpAccessChain %_ptr_Uniform_v3float
// CHECK: [[VALUE:%[A-Za-z0-9_]+]] = OpLoad %v3float [[SOURCE]]
// CHECK: OpBranch [[MERGE:%[A-Za-z0-9_]+]]
// CHECK: [[MERGE]] = OpLabel
// CHECK: [[RESULT:%[A-Za-z0-9_]+]] = OpPhi %v3float {{.*}}[[VALUE]] [[DEFINED]]
// CHECK: OpCompositeConstruct %v4float [[RESULT]] %float_1

[shader("vertex")]
entry_point main(condition : uint, [SystemValue("Position")] entryPointResult : out float4)
{
    var result : float3;

    if (condition != 0)
    {
        result = g_constants.value;
    }

    { entryPointResult = float4(result, 1.0); return; }
}
