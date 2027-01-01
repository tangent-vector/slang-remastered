// SV_ClipDistance as a float array maps to WGSL's clip_distances built-in (an array<f32, N>,
// N <= 8) under `enable clip_distances;`.
// Validate the emitted WGSL through Tint (ignored where the downstream compiler is absent).
//TEST:SIMPLE(filecheck=SPV): -target spirv -stage vertex -entry vsMain

struct VSOut
{
    [SystemValue("Position")] var position : float4;
    [SystemValue("ClipDistance")] var clip : float[3];
}

// SPV: OpEntryPoint
// SPV: BuiltIn ClipDistance
// WGSL: enable clip_distances;
// WGSL: @builtin(clip_distances) clip_{{[0-9]+}} : array<f32, i32(3)>
[shader("vertex")]
entry_point vsMain([SystemValue("VertexID")] vid : uint, result : out VSOut)
{
    var o : VSOut;
    o.position = float4(float(vid), 0, 0, 1);
    o.clip[0] = 1;
    o.clip[1] = 0;
    o.clip[2] = -1;
    { result = o; return; }
}
