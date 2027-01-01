// Verifies that reserved descriptor spaces are honored when function
// or branch coverage is enabled without line coverage.

//TEST:SIMPLE(filecheck=FUNC):-target spirv-asm -stage compute -entry computeMain -profile spirv_1_5 -trace-function-coverage -trace-coverage-reserved-space 0
//TEST:SIMPLE(filecheck=BRANCH):-target spirv-asm -stage compute -entry computeMain -profile spirv_1_5 -trace-branch-coverage -trace-coverage-reserved-space 0

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    if (tid.x == 0)
    {
        var x : int = 1 + 2;
    }
}

//FUNC-DAG: OpDecorate %__slang_coverage Binding 0
//FUNC-DAG: OpDecorate %__slang_coverage DescriptorSet 1

//BRANCH-DAG: OpDecorate %__slang_coverage Binding 0
//BRANCH-DAG: OpDecorate %__slang_coverage DescriptorSet 1
