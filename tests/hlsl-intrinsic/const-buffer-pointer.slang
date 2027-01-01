//TEST:SIMPLE(filecheck=SPV):-target spirv -profile glsl_450 -entry main -stage compute
// SPV: OpMemoryModel PhysicalStorageBuffer64
// SPV: OpEntryPoint GLCompute {{.*}} "main" {{.*}}
// SPV: OpTypePointer PhysicalStorageBuffer
// SPV: OpConvertPtrToU
// SPV: OpINotEqual
struct MyStruct
{
    var position : float4;
    var transform : float4x4;
}

// CHECK: layout(buffer_reference, std430, buffer_reference_align = 4) buffer BufferPointer_MyStruct
// CHECK-NEXT: {
// CHECK-NEXT: MyStruct{{.*}} _data;
// CHECK-NEXT: }

// CHECK: struct ConstBufferPointer
// CHECK-NEXT: {
// CHECK-NEXT: BufferPointer_MyStruct{{.*}} _ptr
// CHECK-NEXT: }

struct Globals
{
    var pStruct : ConstBufferPointer<MyStruct>;
}

param gGlobals : ConstantBuffer<Globals>;

param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point main([SystemValue("DispatchThreadID")] tid : int3)
{
    if (gGlobals.pStruct.isValid())
    {
        var s : MyStruct = gGlobals.pStruct.get();
        outputBuffer[tid.x] = uint(s.position.x);
        var s1 : MyStruct = gGlobals.pStruct[3];
        outputBuffer[tid.x + 1] = uint(s1.position.x);
    }
}
