//TEST:SIMPLE(filecheck=SPIRV0):-profile cs_5_0 -D __SLANG__ -target spirv-asm
// SPIRV0: OpEntryPoint
// SPIRV0-DAG: OpDecorate %gBuffer Binding 0
// SPIRV0-DAG: OpDecorate %gBuffer DescriptorSet 0
//TEST:SIMPLE(filecheck=SPIRV1):-profile cs_5_0 -verify-debug-serial-ir -D __SLANG__ -target spirv-asm
// SPIRV1: OpEntryPoint
// SPIRV1-DAG: OpDecorate %gBuffer Binding 0
// SPIRV1-DAG: OpDecorate %gBuffer DescriptorSet 0

// Check output for `[allow_uav_conditional]`

#ifndef __SLANG__
#define gBuffer gBuffer_0
#endif

RWStructuredBuffer<uint> gBuffer : register(u0);

[numthreads(16,1,1)]
void main(
	uint tid : SV_DispatchThreadID)
{
	uint index = tid;

	[allow_uav_condition]
	for(;;)
	{
		if(gBuffer[index] == 0)
			break;
		index = gBuffer[index];
		gBuffer[index]--;
	}
}
