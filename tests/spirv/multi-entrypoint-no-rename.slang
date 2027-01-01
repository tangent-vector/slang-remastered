//TEST:SIMPLE(filecheck=CHECK): -entry missShader -entry missShader2 -target spirv
//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK: OpEntryPoint MissKHR %missShader "missShader"
// CHECK: OpEntryPoint MissKHR %missShader2 "missShader2"

struct RayPayload{}
[shader("miss")]
entry_point missShader(payload : inout RayPayload) { }

[shader("miss")]
entry_point missShader2(payload : inout RayPayload)  { }