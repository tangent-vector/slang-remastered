//TEST:SIMPLE(filecheck=CHECK3):-target spirv -entry main -stage compute

param buffer : RWStructuredBuffer<int>[];

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // CHECK0: buffer_{{.*}}[nonuniformEXT({{.*}})]

    // CHECK1: buffer_{{.*}}[NonUniformResourceIndex(_{{.*}})]

    // CHECK2-DAG: OpDecorate %[[VAR1:[a-zA-Z0-9_]+]] NonUniform
    // CHECK2-DAG: OpDecorate %[[VAR2:[a-zA-Z0-9_]+]] NonUniform
    // CHECK2-DAG: OpDecorate %[[VAR3:[a-zA-Z0-9_]+]] NonUniform
    // CHECK2: %[[VAR1]] = OpCopyObject %{{.*}}
    // CHECK2: %[[VAR2]] = OpAccessChain %_ptr_Uniform_int %buffer_{{.*}} %[[VAR1]]
    // CHECK2: OpStore  %[[VAR2]] %{{.*}}
    // CHECK2: %[[VAR3]] = OpCopyObject %{{.*}}
    // CHECK2: %{{.*}} = OpBitcast %int %[[VAR3]]

    // CHECK3-DAG: %[[AC1:[a-zA-Z0-9_]+]] = OpAccessChain %_ptr_StorageBuffer_RWStructuredBuffer %buffer %[[IDX1:[a-zA-Z0-9_]+]]
    // CHECK3-DAG: OpDecorate %[[IDX1]] NonUniform
    // CHECK3-DAG: OpDecorate %[[AC1]] NonUniform
    // CHECK3-DAG: %{{.*}} = OpAccessChain %_ptr_StorageBuffer_int %[[AC1]]
    // CHECK3-DAG: %[[AC2:[a-zA-Z0-9_]+]] = OpAccessChain %_ptr_StorageBuffer_RWStructuredBuffer %buffer %[[IDX2:[a-zA-Z0-9_]+]]
    // CHECK3-DAG: OpDecorate %[[IDX2]] NonUniform
    // CHECK3-DAG: OpDecorate %[[AC2]] NonUniform
    // CHECK3-DAG: %{{.*}} = OpAccessChain %_ptr_StorageBuffer_int %[[AC2]]

    // CHECK4: Array<RWStructuredBuffer<int>>  [[BUFFER:buffer[_0-9]*]];
    // CHECK4: [[GLOBALPARAMS:globalParams[_0-9]*]]->[[BUFFER]][_S{{[0-9]+}}]
    // CHECK4: [[GLOBALPARAMS]]->[[BUFFER]][int(_S{{[0-9]+}})]
    var buffer1 : RWStructuredBuffer<int> = buffer[NonUniformResourceIndex(NonUniformResourceIndex(NonUniformResourceIndex(dispatchThreadID.x)))];
    buffer1[0] = 1;

    var buffer2 : RWStructuredBuffer<int> = buffer[int(NonUniformResourceIndex(uint(float(dispatchThreadID.x))))];
    buffer2[0] = 1;
}
