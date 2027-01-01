//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry main -stage fragment

// SPIRV: OpDecorate %{{.*}} BuiltIn DeviceIndex
// GLSL: gl_DeviceIndex

import glsl;

struct PSIn
{
    var color : float3;
}

[shader("fragment")]
entry_point main(pin : PSIn, result : out float4)
{
    { result = float4(pin.color, float(gl_DeviceIndex)); return; }
}
