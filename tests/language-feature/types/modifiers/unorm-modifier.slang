// unorm-modifier.slang

//TEST:SIMPLE(filecheck=SPIRV):-profile cs_5_0 -entry main -D __SLANG__ -target spirv-asm
// SPIRV: OpEntryPoint
// SPIRV-DAG: OpDecorate %output Binding 1
// SPIRV-DAG: OpDecorate %output DescriptorSet 0
// SPIRV-DAG: OpDecorate %input Binding 0
// SPIRV-DAG: OpDecorate %input DescriptorSet 0

// Check that this compiler for glsl (without using the modifiers)
// CHECK: uniform textureBuffer input_0;
// CHECK: texelFetch((input_0)

#ifndef __SLANG__
#define input input_0
#define output output_0
#endif


Buffer<unorm float4> input;
RWStructuredBuffer<float4> output;

[numthreads(4, 1, 1)]
void main(uint3 dispatchThreadID : SV_DispatchThreadID)
{
    uint tid = dispatchThreadID.x;
    output[tid] = input[tid];
}
