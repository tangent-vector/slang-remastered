//TEST:SIMPLE(filecheck=CHECK_ERROR,exit-code=2): -target spirv -entry psmain -profile vs_6_0
//TEST:SIMPLE(filecheck=CHECK_ERROR,exit-code=2): -target spirv -entry vsmain -profile ps_6_0

//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry vsmain -profile vs_6_0
//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry psmain -profile vs_6_0 -ignore-capabilities
//TEST:SIMPLE(filecheck=CHECK,no-downstream-validation): -target spirv -entry vsmain -profile ps_6_0 -ignore-capabilities

// CHECK_ERROR: warning[E36112]
// CHECK-NOT: E36112

struct CameraProperties {
    var MVP : float4x4;
}

[vk.push_constant]
param Cam : ConstantBuffer<CameraProperties>;

struct VSOutput {
    [SystemValue("POSITION")] var PositionCS : float4;
    var Color : float3;
}

[shader("vertex")]
entry_point vsmain(PositionOS : float3, Color : float3, result : out VSOutput)
{
    var output : VSOutput = VSOutput();
    output.PositionCS = mul(Cam.MVP, float4(PositionOS, 1));
    output.Color = Color;
    { result = output; return; }
}

[shader("pixel")]
entry_point psmain(input : VSOutput, [SystemValue("TARGET")] result : out float4)
{
    { result = float4(input.Color, 1); return; }
}
