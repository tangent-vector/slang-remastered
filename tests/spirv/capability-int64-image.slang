//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry computeMain -stage compute

// CHECK-DAG: OpCapability Int64ImageEXT{{$}}
// CHECK-DAG: OpCapability Int64{{$}}
// CHECK-DAG: OpCapability Shader{{$}}
// CHECK-DAG: OpExtension "SPV_EXT_shader_image_int64"

param image : DescriptorHandle<Texture2D<uint64_t>>;
param outval : uint64_t*;

[shader("compute")]
entry_point computeMain()
{
    *outval = image.Load(int3(0));
}
