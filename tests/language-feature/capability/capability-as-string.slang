//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -profile spirv_1_3 -capability spvAtomicFloat64MinMaxEXT

// Tests if slang being providing capabilities as a string works as intended

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[require(SPV_EXT_shader_atomic_float_min_max)]
func foo() {}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    foo();
    outputBuffer[0] = 1;
}

//CHECK: 1
