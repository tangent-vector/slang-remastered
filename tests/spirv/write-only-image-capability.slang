//TEST:SIMPLE(filecheck=CHECK):-target spirv

// When using a write-only texture (WTexture2D) without an explicit format,
// only StorageImageWriteWithoutFormat should be required, not
// StorageImageReadWithoutFormat.
// See: https://github.com/shader-slang/slang/issues/9997

// CHECK-NOT: OpCapability StorageImageReadWithoutFormat
// CHECK: OpCapability StorageImageWriteWithoutFormat
// CHECK: OpDecorate {{.*}} NonReadable
// CHECK-NOT: OpCapability StorageImageReadWithoutFormat

param writeOnlyTexture : WTexture2D<float4>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    writeOnlyTexture.Store(int2(0, 0), float4(0, 0, 0, 1));
}
