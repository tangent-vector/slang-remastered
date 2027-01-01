//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -entry computeMain -stage compute

// CHECK: OpCapability CooperativeVectorTrainingNV
// CHECK: OpCooperativeVectorOuterProductAccumulateNV
// CHECK: OpCooperativeVectorReduceSumAccumulateNV

param outerProductOutput : RWByteAddressBuffer;
param reduceSumOutput : RWByteAddressBuffer;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var vecA : CoopVec<half, 4>;
    var vecB : CoopVec<half, 8>;

    for (var i : int = 0; i < vecA.getCount(); ++i)
        vecA[i] = half(i + 1);

    for (var i : int = 0; i < vecB.getCount(); ++i)
        vecB[i] = half(i + 1);

    coopVecOuterProductAccumulate(
        vecA,
        vecB,
        outerProductOutput,
        0,
        32,
        CoopVecMatrixLayout.TrainingOptimal,
        CoopVecComponentType.Float16,
    );

    coopVecReduceSumAccumulate(
        vecA,
        reduceSumOutput,
        0,
    );
}
