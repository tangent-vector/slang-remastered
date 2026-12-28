// gh-666.slang

//TEST:SIMPLE(filecheck=SPIRV):-profile ps_5_0 -entry main -D __SLANG__ -target spirv-asm
// SPIRV: OpEntryPoint
// SPIRV-DAG: OpDecorate %entryPointParam_main Location 0

static const uint foo = 1;
static const uint bar = foo;

float4 main() : SV_TARGET
{
	return bar;
}
