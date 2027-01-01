//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry computeMain -stage compute

// Check that structured-buffer element pointers preserve layout-derived
// ArrayStride decorations, including the default StructuredBuffer layout.

// CHECK-DAG: OpDecorate %[[PTR_140:_ptr_StorageBuffer_float[A-Za-z0-9_]*]] ArrayStride 16
// CHECK-DAG: OpDecorate %[[PTR_430:_ptr_StorageBuffer_float[A-Za-z0-9_]*]] ArrayStride 4
// CHECK-DAG: OpDecorate %[[PTR_DEFAULT:_ptr_StorageBuffer_v3float[A-Za-z0-9_]*]] ArrayStride 16
// CHECK-DAG: %[[V3:[A-Za-z0-9_]+]] = OpTypeVector %float 3
// CHECK-DAG: %[[PTR_140]] = OpTypePointer StorageBuffer %float
// CHECK-DAG: %[[PTR_430]] = OpTypePointer StorageBuffer %float
// CHECK-DAG: %[[PTR_DEFAULT]] = OpTypePointer StorageBuffer %[[V3]]
// CHECK: OpPtrAccessChain %[[PTR_140]]
// CHECK: OpPtrAccessChain %[[PTR_430]]
// CHECK: OpPtrAccessChain %[[PTR_DEFAULT]]

param input140 : StructuredBuffer<float, Std140DataLayout>;
param input430 : StructuredBuffer<float, Std430DataLayout>;
param inputDefault : StructuredBuffer<float3>;
param output : RWStructuredBuffer<float>;

func readNext<L:IBufferDataLayout>(buffer : StructuredBuffer<float, L>) -> float
{
    let pointer = __getStructuredBufferElementPtr(buffer, 0);
    return pointer[1];
}

func readDefaultNext(buffer : StructuredBuffer<float3>) -> float
{
    let pointer = __getStructuredBufferElementPtr(buffer, 0);
    return pointer[1].x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    output[0] = readNext(input140);
    output[1] = readNext(input430);
    output[2] = readDefaultNext(inputDefault);
}
