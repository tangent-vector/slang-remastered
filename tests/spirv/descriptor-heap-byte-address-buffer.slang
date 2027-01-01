// Regression test for descriptor-heap sourced ByteAddressBuffer values.
// Byte-address-buffer legalization must rewrite heap loads to equivalent
// structured-buffer heap loads before target emission.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=RUNTIME): -output-using-type -render-feature bindless -Xslang -DRUNTIME
//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -entry computeMain -stage compute -capability spvDescriptorHeapEXT
//TEST:SIMPLE(filecheck=FRAG): -target spirv-asm -entry fragmentMain -stage fragment -capability spvDescriptorHeapEXT

// RUNTIME: type: uint
// RUNTIME-NEXT: 4
// RUNTIME-NEXT: 8
// RUNTIME-NEXT: 0
// RUNTIME-NEXT: 5

// CHECK: OpCapability DescriptorHeapEXT
// CHECK-NOT: ByteAddressBuffer
// CHECK: %v4uint = OpTypeVector %uint 4
// CHECK: %_runtimearr_v4uint = OpTypeRuntimeArray %v4uint
// CHECK: %StructuredBuffer = OpTypeStruct %_runtimearr_v4uint
// CHECK: %_ptr_StorageBuffer_StructuredBuffer = OpTypePointer StorageBuffer %StructuredBuffer
// CHECK: %_ptr_StorageBuffer_v4uint = OpTypePointer StorageBuffer %v4uint
// CHECK: %RWStructuredBuffer = OpTypeStruct %_runtimearr_uint
// CHECK: %_ptr_StorageBuffer_RWStructuredBuffer = OpTypePointer StorageBuffer %RWStructuredBuffer
// CHECK: OpBufferPointerEXT %_ptr_StorageBuffer_StructuredBuffer
// CHECK: OpAccessChain %_ptr_StorageBuffer_v4uint
// CHECK: OpLoad %v4uint
// CHECK: OpBufferPointerEXT %_ptr_StorageBuffer_RWStructuredBuffer
// CHECK: OpAccessChain %_ptr_StorageBuffer_uint
// CHECK: OpAtomicIAdd

// FRAG: OpCapability DescriptorHeapEXT
// FRAG-NOT: ByteAddressBuffer
// FRAG: %RasterizerOrderedStructuredBuffer = OpTypeStruct %_runtimearr_uint
// FRAG: %_ptr_StorageBuffer_RasterizerOrderedStructuredBuffer = OpTypePointer StorageBuffer %RasterizerOrderedStructuredBuffer
// FRAG: OpBufferPointerEXT %_ptr_StorageBuffer_RasterizerOrderedStructuredBuffer
// FRAG: OpAccessChain %_ptr_StorageBuffer_uint

// DXIL: result code = 0

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=output
param output : RWStructuredBuffer<uint>;

//TEST_INPUT: set readOnlyBuffer = ubuffer(data=[4 5 6 7], stride=4)
param readOnlyBuffer : ByteAddressBuffer.Handle;

//TEST_INPUT: set readWriteBuffer = ubuffer(data=[0 0 0 0], stride=4)
param readWriteBuffer : RWByteAddressBuffer.Handle;

//TEST_INPUT: set rasterOrderedBuffer = ubuffer(data=[0 0 0], stride=4)
param rasterOrderedBuffer : RasterizerOrderedByteAddressBuffer.Handle;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    let vectorValue = readOnlyBuffer.Load<uint4>(0);
    let value0 = vectorValue.x;
    readWriteBuffer.Store<uint>(4, value0 * 2);

    var original : uint = 0;
    readWriteBuffer.InterlockedAdd(0, vectorValue.y, original);

    output[0] = value0;
    output[1] = readWriteBuffer.Load<uint>(4);
    output[2] = original;
    output[3] = readWriteBuffer.Load<uint>(0);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point hlslMain()
{
    // Public HLSL ByteAddressBuffer APIs emit native methods, so this entry
    // directly exercises equivalent-structured-buffer descriptor-heap lowering.
    let readOnlyStructured = __getEquivalentStructuredBuffer<uint>(readOnlyBuffer);
    let readWriteStructured = __getEquivalentStructuredBuffer<uint>(readWriteBuffer);

    output[0] = readOnlyStructured[0];
    output[1] = readWriteStructured[0];
    readWriteStructured[1] = 7;

    var original : uint = 0;
    InterlockedAdd(readWriteStructured[2], 5, original);
    output[2] = original;
}

[shader("fragment")]
entry_point fragmentMain([SystemValue("Target")] result : out float4)
{
    rasterOrderedBuffer.Store<uint>(8, 1);
    { result = float4(rasterOrderedBuffer.Load<uint>(8), 0, 0, 1); return; }
}
