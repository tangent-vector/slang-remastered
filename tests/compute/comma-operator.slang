// comma-operator.slang

//TEST:COMPARE_COMPUTE(targets=all): -xslang -Wno-41024

// Test that the "comma operator" behaves as expected

// We will also include a cross-compilation test just to
// confirm that the generated SPIR-V (and by extension DXIL/DXBC)
// doesn't include a subroutine defintion/call for `operator,`

//TEST:SIMPLE(filecheck=SPIRV):-target spirv-asm -entry computeMain -stage compute -Wno-41024
// SPIRV-DAG: OpCapability Shader
// SPIRV-DAG: OpExtension "SPV_KHR_storage_buffer_storage_class"
// SPIRV: OpEntryPoint GLCompute %computeMain "main"
// SPIRV-DAG: OpExecutionMode %computeMain LocalSize 4 1 1
// SPIRV-DAG: OpDecorate %{{[A-Za-z0-9_]+}} BuiltIn GlobalInvocationId
// SPIRV-DAG: OpDecorate %outputBuffer Binding 0
// SPIRV-DAG: OpDecorate %outputBuffer DescriptorSet 0

int test(int inVal)
{
	int a = inVal;

	// We expect the left operand to `operator,` to be
	// evaluated before the right operand, and for the
	// result to be the value of the right operand
	//
	return a*=2, a+1;
}

//TEST_INPUT:ubuffer(data=[0 1 2 3], stride=4):out,name=outputBuffer
RWStructuredBuffer<int> outputBuffer;

[numthreads(4, 1, 1)]
void computeMain(uint3 dispatchThreadID : SV_DispatchThreadID)
{
	uint tid = dispatchThreadID.x;
	int inVal = outputBuffer[tid];
	int outVal = test(inVal);
	outputBuffer[tid] = outVal;
}