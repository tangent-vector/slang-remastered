//TEST:SIMPLE(filecheck=SPIRV):-stage compute -entry computeMain -target spirv-asm

// Ensure SPIRV emits Aligned operand for OpStore to PhysicalStorageBuffer pointers
// SPIRV: OpStore %{{[0-9]+}} %{{[0-9]+}} Aligned

struct Foo
{
    var x : uint; var y : uint; var z : uint; var w : uint;
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain(@Uniform src : Foo*, @Uniform dst : Foo*, [SystemValue("DispatchThreadID")] tid : uint)
{
    dst[tid] = src[tid];
}
