//TEST:SIMPLE(filecheck=SPIRV):-profile ps_5_0 -entry main -warnings-disable 31106,31107 -D __SLANG__ -target spirv-asm
// SPIRV: OpEntryPoint
// SPIRV-DAG: OpDecorate %C Binding 0
// SPIRV-DAG: OpDecorate %C DescriptorSet 0
// SPIRV-DAG: OpDecorate %C_t0 Binding 1
// SPIRV-DAG: OpDecorate %C_t0 DescriptorSet 0
// SPIRV-DAG: OpDecorate %C_s Binding 3
// SPIRV-DAG: OpDecorate %C_s DescriptorSet 0
// SPIRV-DAG: OpDecorate %C_t1 Binding 2
// SPIRV-DAG: OpDecorate %C_t1 DescriptorSet 0
// SPIRV-DAG: OpDecorate %entryPointParam_main Location 0

// Make sure we don't crash when desugaring resource in structs,
// when the user also declares multiple variables with a
// single declaration.

#ifdef __SLANG__

cbuffer C
{
    Texture2D t0, t1;
    SamplerState s;
    float2 uv;
};

float4 main() : SV_Target
{
    return t0.Sample(s, uv)
         + t1.Sample(s, uv);
}

#else

struct SLANG_ParameterGroup_C_0
{
    float2 uv_0;
};

cbuffer C_0 : register(b0)
{
    SLANG_ParameterGroup_C_0 C_0;
};

Texture2D C_t0_0 : register(t0);
Texture2D C_t1_0 : register(t1);
SamplerState C_s_0 : register(s0);

float4 main() : SV_TARGET
{
    return C_t0_0.Sample(C_s_0, C_0.uv_0)
         + C_t1_0.Sample(C_s_0, C_0.uv_0);
}

#endif


