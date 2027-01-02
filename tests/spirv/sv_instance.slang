//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK-DAG: %[[REG1:[0-9a-zA-Z_]+]] = OpLoad %int %gl_BaseInstance
// CHECK-DAG: %[[REG2:[0-9a-zA-Z_]+]] = OpLoad %int %gl_InstanceIndex
// CHECK-DAG: OpISub %int %[[REG2]] %[[REG1]]

// GLSL: gl_InstanceIndex - gl_BaseInstance

[shader("vertex")]
entry_point vertMain([SystemValue("InstanceID")] i : int, [SystemValue("Position")] result : out float4)
{
    { result = float4(float(i)); return; }
}
