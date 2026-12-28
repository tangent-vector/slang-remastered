//TEST:SIMPLE(filecheck=SPIRV):-profile ps_5_1 -entry main -parameter-blocks-use-register-spaces -D __SLANG__ -target spirv-asm
// SPIRV: OpEntryPoint
// SPIRV-DAG: OpDecorate %v Location 0
// SPIRV-DAG: OpDecorate %p_s Binding 2
// SPIRV-DAG: OpDecorate %p_s DescriptorSet 0
// SPIRV-DAG: OpDecorate %p_ta Binding 1
// SPIRV-DAG: OpDecorate %p_ta DescriptorSet 0
// SPIRV-DAG: OpDecorate %p_t Binding 0
// SPIRV-DAG: OpDecorate %p_t DescriptorSet 0
// SPIRV-DAG: OpDecorate %entryPointParam_main Location 0

// Confirm that Slang `ParameterBlock<T>` generates
// parameter bindings like we expect.


float4 use(float4 val) { return val; };
float4 use(Texture2D t, SamplerState s) { return t.Sample(s, 0.0); }

#ifdef __SLANG__

struct S
{
	Texture2D 		t;
	Texture2D 		ta[4];
	SamplerState 	s;	
};

ParameterBlock<S> p;

float4 main(float v : V) : SV_Target
{
	return use(p.ta[int(v)], p.s)
		+ use(p.t, p.s);
}

#else

#define t p_t_0
#define ta p_ta_0
#define s p_s_0

Texture2D t : register(t0, space0);
Texture2D ta[4] : register(t1, space0);
SamplerState s : register(s0, space0);

float4 main(float v : V) : SV_TARGET
{
	return use(ta[int(v)], s)
		+ use(t, s);
}

#endif
