//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv

struct VertexOutput
{
    var color : float;
}

[shader("fragment")]
entry_point fsmain(vout : VertexOutput, [SystemValue("Target")] result : out float4)
{
    // CHECK: error{{.*}}39027
    { result = GetAttributeAtVertex(vout.color, 0); return; } // error: color must be decorated with `nointerpolation`.
}
