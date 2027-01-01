// sv-coverage.slang

//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry main -stage fragment

[shader("fragment")]
entry_point main(
	color : float4,
	[SystemValue("Coverage")] inputCoverage : uint,
	[SystemValue("Coverage")] outputCoverage : out uint, [SystemValue("Target")] result : out float4)
{
    // CHECK: OpDecorate %gl_SampleMask{{.*}} BuiltIn SampleMask
    // CHECK: %gl_SampleMask{{.*}} = OpVariable %_ptr_Input__arr_int_{{u?}}int_1 Input
	outputCoverage = inputCoverage ^ 1;
	{ result = color; return; }
}
