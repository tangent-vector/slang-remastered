//TEST:SIMPLE(filecheck=SPIRV): -target spirv

// SPIRV: OpDecorate %{{.*}} BuiltIn DrawIndex
// GLSL: gl_DrawID

struct VertexIn
{
    var position : float3;
    [SystemValue("DrawIndex")] var drawIndex : int;
}

[shader("vertex")]
entry_point vsMain(vin : VertexIn, [SystemValue("Position")] result : out float4)
{
    { result = float4(vin.position, float(vin.drawIndex)); return; }
}
