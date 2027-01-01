//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage compute

// Regression test for https://github.com/shader-slang/slang/issues/10525
// Ensure NonUniform decorations are placed on the actual resource operands
// consumed by memory/sampling instructions, not just on the index/access-chain.
//
// This test uses bindless __DynamicResource + asOpaqueDescriptor to exercise
// the CastDynamicResource -> function-call specialization path (in
// slang-ir-specialize-function-call.cpp). The other nonuniform-*.slang tests
// use typed arrays and exercise the getElement/getElementPtr legalization path.

// Capabilities:
// CHECK-DAG: OpCapability ShaderNonUniform
// CHECK-DAG: OpCapability StorageBufferArrayNonUniformIndexing
// CHECK-DAG: OpCapability SampledImageArrayNonUniformIndexing
// CHECK-DAG: OpCapability StorageImageArrayNonUniformIndexing

// Structured buffer: access chain and inner element pointer must be NonUniform.
// CHECK-DAG: %[[SBAC:[A-Za-z0-9_]+]] = OpAccessChain %_ptr_StorageBuffer_StructuredBuffer %bindless_storage_buffers %{{[A-Za-z0-9_]+}}
// CHECK-DAG: OpDecorate %[[SBAC]] NonUniform
// CHECK-DAG: %[[SBEP:[A-Za-z0-9_]+]] = OpAccessChain %_ptr_StorageBuffer_float %[[SBAC]]
// CHECK-DAG: OpDecorate %[[SBEP]] NonUniform
// CHECK-DAG: %[[SBLOAD:[A-Za-z0-9_]+]] = OpLoad %float %[[SBEP]]
// CHECK-DAG: OpDecorate %[[SBLOAD]] NonUniform

// Texture access chain and the load that reads the texture from it must be
// NonUniform.
// CHECK-DAG: %[[TEXAC:[A-Za-z0-9_]+]] = OpAccessChain %_ptr_UniformConstant_{{[A-Za-z0-9_]+}} %bindless_storage_buffers_0 %{{[A-Za-z0-9_]+}}
// CHECK-DAG: OpDecorate %[[TEXAC]] NonUniform
// CHECK-DAG: %[[TEXLOAD:[A-Za-z0-9_]+]] = OpLoad %{{[A-Za-z0-9_]+}} %[[TEXAC]]
// CHECK-DAG: OpDecorate %[[TEXLOAD]] NonUniform

// The OpSampledImage result consumed by the sample must be NonUniform; bind it
// to its defining instruction rather than matching the name alone.
// CHECK-DAG: %[[SAMPLED:[A-Za-z0-9_]+]] = OpSampledImage %{{[A-Za-z0-9_]+}} %{{[A-Za-z0-9_]+}} %{{[A-Za-z0-9_]+}}
// CHECK-DAG: OpDecorate %[[SAMPLED]] NonUniform

// Storage image: access chain and loaded image must be NonUniform.
// CHECK-DAG: %[[RWAC:[A-Za-z0-9_]+]] = OpAccessChain %_ptr_UniformConstant_{{[A-Za-z0-9_]+}} %bindless_storage_buffers_1 %{{[A-Za-z0-9_]+}}
// CHECK-DAG: OpDecorate %[[RWAC]] NonUniform
// CHECK-DAG: %[[RWLOAD:[A-Za-z0-9_]+]] = OpLoad %{{[A-Za-z0-9_]+}} %[[RWAC]]
// CHECK-DAG: OpDecorate %[[RWLOAD]] NonUniform

param render_target : RWTexture1D<float>;
param sampler : SamplerState;
param bindless_storage_buffers : __DynamicResource<__DynamicResourceKind.General>[];

[shader("compute")]
[numthreads(8, 8, 1)]
entry_point main([SystemValue("DispatchThreadID")] index : uint)
{
    let buffer : StructuredBuffer<float> = bindless_storage_buffers[NonUniformResourceIndex(index)]
            .asOpaqueDescriptor<StructuredBuffer<float>>();

    let tex1d : Texture1D<float> = bindless_storage_buffers[NonUniformResourceIndex(index)]
            .asOpaqueDescriptor<Texture1D<float>>();

    let rwtex1d : RWTexture1D<float> = bindless_storage_buffers[NonUniformResourceIndex(index)]
            .asOpaqueDescriptor<RWTexture1D<float>>();

    render_target[0] = buffer[0];
    render_target[1] = tex1d[0];
    render_target[2] = tex1d.SampleLevel(sampler, 0.0, 0);
    rwtex1d[0] = 1.0;
}
