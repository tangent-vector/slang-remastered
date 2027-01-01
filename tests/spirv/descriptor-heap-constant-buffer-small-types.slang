// A descriptor-heap `ConstantBuffer<T>` whose element uses 16-bit storage must declare the
// matching 8/16-bit storage capability. The untyped Uniform buffer pointer accesses the
// pointee just like a typed pointer would, so it needs the same capability a typed pointer
// to that type requires.

//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -entry main -stage compute -capability spvDescriptorHeapEXT

struct SmallData
{
    var a : half;
    var b : uint16_t;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] tid : uint3)
{
    var uniforms : ConstantBuffer<SmallData> = ResourceDescriptorHeap[0];
    var output : RWStructuredBuffer<float> = ResourceDescriptorHeap[1];
    output[tid.x] = float(uniforms.a) + float(uniforms.b);
}

// The 16-bit uniform-storage capability must be declared for the untyped Uniform access.
// CHECK-DAG: OpCapability UniformAndStorageBuffer16BitAccess
// CHECK-DAG: OpTypeBufferEXT Uniform
// CHECK-DAG: OpTypeUntypedPointerKHR Uniform{{$}}
