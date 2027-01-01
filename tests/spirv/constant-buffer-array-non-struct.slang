// Regression test: arrays of ConstantBuffer<T> with a non-struct element type
// should preserve the outer array while wrapping T in a SPIR-V block struct.

//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm -entry main -stage compute -capability spvDescriptorHeapEXT

[vk.binding(0, 0)]
param inputs : ConstantBuffer<float>[4];

param output : RWStructuredBuffer<float>;

[shader("compute")]
[NumThreads(1, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] tid : uint3)
{
    var index : uint = tid.x & 3;
    output[0] = inputs[index];
}

// CHECK: OpName %[[CB:cbuffer_float_t]] "cbuffer_float_t"
// CHECK: OpDecorate %[[CB]] Block
// CHECK: OpMemberDecorate %[[CB]] 0 Offset 0
// CHECK: %[[ARRAY:_arr_cbuffer_float_t_int_4]] = OpTypeArray %[[CB]] %int_4
// CHECK: %[[ARRAY_PTR:_ptr_Uniform__arr_cbuffer_float_t_int_4]] = OpTypePointer Uniform %[[ARRAY]]
// CHECK: %[[CB_PTR:_ptr_Uniform_cbuffer_float_t]] = OpTypePointer Uniform %[[CB]]
// CHECK: %[[ELEM_ADDR:[A-Za-z0-9_]+]] = OpAccessChain %[[CB_PTR]] %inputs %[[INDEX:[A-Za-z0-9_]+]]
// CHECK: OpAccessChain %_ptr_Uniform_float %[[ELEM_ADDR]] %int_0
