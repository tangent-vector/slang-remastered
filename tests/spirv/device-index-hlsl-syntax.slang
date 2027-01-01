//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry main

// SPIRV: OpDecorate %{{.*}} BuiltIn DeviceIndex
// GLSL: gl_DeviceIndex

struct PSIn
{
    var color : float3;
    [SystemValue("DeviceIndex")] var deviceIndex : int;
}

[shader("fragment")]
entry_point main(pin : PSIn, result : out float4)
{
    { result = float4(pin.color, float(pin.deviceIndex)); return; }
}
