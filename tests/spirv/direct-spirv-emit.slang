// direct-spirv-emit.slang

//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry computeMain -stage compute

// Test ability to directly output SPIR-V

// CHECK: OpCapability Shader
// CHECK: OpMemoryModel Logical GLSL450
// CHECK: OpEntryPoint GLCompute %computeMain "main"
// CHECK: OpExecutionMode %computeMain LocalSize 4 1 1

[shader("compute")]
[numthreads(4,1,1)]
entry_point computeMain()
{}
