//TEST:SIMPLE(filecheck=CHECK):-target spirv

// When using a read-write texture (RWTexture2D) without an explicit format,
// both StorageImageReadWithoutFormat and StorageImageWriteWithoutFormat
// should be required.
// Companion to write-only-image-capability.slang.

// CHECK-DAG: OpCapability StorageImageReadWithoutFormat
// CHECK-DAG: OpCapability StorageImageWriteWithoutFormat

param rwTexture : RWTexture2D<float4>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    rwTexture[int2(0, 0)] = rwTexture[int2(1, 1)];
}
