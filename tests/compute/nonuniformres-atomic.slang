//TEST:SIMPLE(filecheck=CHECK3):-target spirv -entry main -stage compute

param texArray : RWTexture2D<uint>[2];

[shader("compute")]
[numthreads(1,1,1)]
entry_point main( [SystemValue("DispatchThreadID")] dispatchThreadID : uint2, [SystemValue("GroupThreadID")] groupThreadID : uint2 )
{

    // CHECK0: {{.*}}imageAtomicAdd(texArray_{{.*}}[nonuniformEXT({{.*}})]

    // CHECK1: InterlockedAdd(texArray_{{.*}}[NonUniformResourceIndex({{.*}})]
    
    // CHECK2-DAG: OpDecorate %[[VAR1:[a-zA-Z0-9_]+]] NonUniform
    // CHECK2-DAG: OpDecorate %[[VAR2:[a-zA-Z0-9_]+]] NonUniform
    // CHECK2-DAG: OpDecorate %[[VAR3:[a-zA-Z0-9_]+]] NonUniform
    // CHECK2: %[[VAR1]] = OpCopyObject %{{.*}}
    // CHECK2: %[[VAR2]] = OpAccessChain %_ptr_UniformConstant_{{.*}} %{{.*}} %[[VAR1]]
    // CHECK2: %[[VAR3]] = OpImageTexelPointer %_ptr_Image_uint %[[VAR2]] %{{.*}}

    // CHECK3-DAG: OpDecorate %[[IDX:[a-zA-Z0-9_]+]] NonUniform
    // CHECK3-DAG: OpDecorate %[[AC:[a-zA-Z0-9_]+]] NonUniform
    // CHECK3: %[[AC]] = OpAccessChain %_ptr_UniformConstant_{{.*}} %texArray %[[IDX]]
    // CHECK3: %{{.*}} = OpImageTexelPointer %_ptr_Image_uint %[[AC]] %{{.*}}
    InterlockedAdd(texArray[NonUniformResourceIndex(dispatchThreadID.x)][uint2(0)], 2);
}
