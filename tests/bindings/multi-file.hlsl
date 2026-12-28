//TEST:SIMPLE(filecheck=SPIRV):-profile sm_4_0 -entry main1 -stage vertex Tests/bindings/multi-file-extra.hlsl -entry main -stage fragment -D __SLANG__ -target spirv-asm
// SPIRV: OpEntryPoint
// SPIRV-DAG: OpDecorate %sharedS Binding 7
// SPIRV-DAG: OpDecorate %sharedS DescriptorSet 0
// SPIRV-DAG: OpDecorate %sharedT Binding 6
// SPIRV-DAG: OpDecorate %sharedT DescriptorSet 0
// SPIRV-DAG: OpDecorate %sharedC Binding 8
// SPIRV-DAG: OpDecorate %sharedC DescriptorSet 0
// SPIRV-DAG: OpDecorate %vertexS Binding 1
// SPIRV-DAG: OpDecorate %vertexS DescriptorSet 0
// SPIRV-DAG: OpDecorate %vertexT Binding 0
// SPIRV-DAG: OpDecorate %vertexT DescriptorSet 0
// SPIRV-DAG: OpDecorate %vertexC Binding 2
// SPIRV-DAG: OpDecorate %vertexC DescriptorSet 0
// SPIRV-DAG: OpDecorate %sharedTV Binding 9
// SPIRV-DAG: OpDecorate %sharedTV DescriptorSet 0
// SPIRV-DAG: OpDecorate %fragmentS Binding 4
// SPIRV-DAG: OpDecorate %fragmentS DescriptorSet 0
// SPIRV-DAG: OpDecorate %fragmentT Binding 3
// SPIRV-DAG: OpDecorate %fragmentT DescriptorSet 0
// SPIRV-DAG: OpDecorate %fragmentC Binding 5
// SPIRV-DAG: OpDecorate %fragmentC DescriptorSet 0
// SPIRV-DAG: OpDecorate %sharedTF Binding 10
// SPIRV-DAG: OpDecorate %sharedTF DescriptorSet 0
// SPIRV-DAG: OpDecorate %entryPointParam_main Location 0

// Here we are going to test that we can correctly generating bindings when we
// are presented with a program spanning multiple input files (and multiple entry points)

// This file provides the vertex shader, while the fragment shader resides in
// the file `multi-file-extra.hlsl`

#include "multi-file-defines.h"

#ifdef __SLANG__
import multi_file_shared;
#else
#include "multi-file-shared.slang"
#endif

Texture2D vertexT R(: register(t0));
SamplerState vertexS R(: register(s0));

BEGIN_CBUFFER(vertexC)
{
    float3 vertexCA;
    float  vertexCB;
    float3 vertexCC;
    float2 vertexCD;
}
END_CBUFFER(vertexC, register(b0))

float4 main1() : SV_POSITION
{
    // Go ahead and use everything here, just to make sure things got placed correctly
    return use(sharedT, sharedS)
        +  use(CBUFFER_REF(sharedC, sharedCD))
        +  use(vertexT, vertexS)
        +  use(CBUFFER_REF(vertexC, vertexCD))
        +  use(sharedTV, vertexS)
        ;
}