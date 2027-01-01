// spirv-version-option.slang

// Test for command-line options to control SPIR-V version used.

//TEST:SIMPLE(filecheck=SPIRV0):-target spirv-asm -profile glsl_450 -entry main -stage compute
// SPIRV0: ; Version: 1.3
// SPIRV0-DAG: OpCapability Shader
// SPIRV0: OpEntryPoint GLCompute %main "main"
// SPIRV0-DAG: OpExecutionMode %main LocalSize 1 1 1
//TEST:SIMPLE(filecheck=SPIRV1):-target spirv-asm -profile glsl_450+spirv_1_1 -entry main -stage compute
// SPIRV1: ; Version: 1.3
// SPIRV1-DAG: OpCapability Shader
// SPIRV1: OpEntryPoint GLCompute %main "main"
// SPIRV1-DAG: OpExecutionMode %main LocalSize 1 1 1
//TEST:SIMPLE(filecheck=SPIRV2):-target spirv-asm -profile glsl_450+spirv_1_2 -entry main -stage compute
// SPIRV2: ; Version: 1.3
// SPIRV2-DAG: OpCapability Shader
// SPIRV2: OpEntryPoint GLCompute %main "main"
// SPIRV2-DAG: OpExecutionMode %main LocalSize 1 1 1
//TEST:SIMPLE(filecheck=SPIRV3):-target spirv-asm -profile glsl_450+spirv_1_3 -entry main -stage compute
// SPIRV3: ; Version: 1.3
// SPIRV3-DAG: OpCapability Shader
// SPIRV3: OpEntryPoint GLCompute %main "main"
// SPIRV3-DAG: OpExecutionMode %main LocalSize 1 1 1
//TEST:SIMPLE(filecheck=SPIRV4):-target spirv-asm -profile glsl_450+spirv_1_4 -entry main -stage compute
// SPIRV4: ; Version: 1.4
// SPIRV4-DAG: OpCapability Shader
// SPIRV4: OpEntryPoint GLCompute %main "main"
// SPIRV4-DAG: OpExecutionMode %main LocalSize 1 1 1
//TEST:SIMPLE(filecheck=SPIRV5):-target spirv-asm -profile glsl_450+spirv_1_5 -entry main -stage compute
// SPIRV5: ; Version: 1.5
// SPIRV5-DAG: OpCapability Shader
// SPIRV5: OpEntryPoint GLCompute %main "main"
// SPIRV5-DAG: OpExecutionMode %main LocalSize 1 1 1

[shader("compute")]
entry_point main()
{}