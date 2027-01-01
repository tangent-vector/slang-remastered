//TEST:SIMPLE(filecheck=CHECK): -target spirv -fvk-use-entrypoint-name

// CHECK-DAG: OpEntryPoint Vertex
// CHECK-DAG: OpEntryPoint Fragment

// We require 1 `Flat` for the fragment input `uint`
// CHECK-DAG: OpDecorate %{{[1-9][0-9]*}} Flat

// CHECK-DAG: OpDecorate %gl_InstanceIndex BuiltIn InstanceIndex

// The vertex shader should be using the builtin InstanceIndex var.
// CHECK: %vmain = OpFunction
// CHECK: InstanceIndex
// CHECK: OpFunctionEnd

// The fragment shader should not be using the builtin InstanceIndex var.
// CHECK: %pmain = OpFunction
// CHECK-NOT: InstanceIndex
// CHECK: OpFunctionEnd

struct VIn
{
    [SystemValue("InstanceID")] var instanceID : uint;
}

struct VSOutput
{
    [SystemValue("Position")] var pos : float4;
    [SystemValue("InstanceID")] var instanceID : uint;
	var color : float4;
}

[shader("vertex")]
entry_point vmain(vin : VIn, result : out VSOutput) {
    var t : VSOutput;
    t.pos = float4(0);
    t.instanceID = vin.instanceID;
    t.color = float4(0, 0, 0, 0);
    { result = t; return; }
}

[shader("pixel")]
entry_point pmain(input : VSOutput, [SystemValue("TARGET")] result : out float4)
{
	{ result = float4(float(input.instanceID), input.color.xyz); return; }
}
