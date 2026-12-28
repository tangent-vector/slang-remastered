//TEST:SIMPLE(filecheck=SPIRV):-profile vs_5_0 -D __SLANG__ -target spirv-asm
// SPIRV: OpEntryPoint

// Allow (but ignore) initializer on `cbuffer` member

cbuffer C : register(b0)
{
	int a = -1;
};

float4 main() : SV_POSITION
{
    return 0;
//	return a;
}
