// WGSL's dpdxFine/dpdyFine/dpdxCoarse/dpdyCoarse and fwidthFine/fwidthCoarse take only f32 and
// vecN<f32>. A half argument is reported at compile time instead of emitting WGSL that Tint rejects.

// A generic wrapper called with float compiles with no diagnostic.
//TEST:SIMPLE(diag=GEN,exit-code=0): -target spirv -entry fragGeneric -stage fragment

// HALF: WGSL derivative built-ins take only f32 values
[shader("fragment")]
entry_point fragHalf([SystemValue("Position")] position : float4, [SystemValue("Target")] result : out float4)
{
    var h : half = half(position.x);
    { result = float4(float(ddx_fine(h)), 0, 0, 1); return; }
}

// HALF2: WGSL derivative built-ins take only f32 values
[shader("fragment")]
entry_point fragHalf2([SystemValue("Position")] position : float4, [SystemValue("Target")] result : out float4)
{
    var h : half2 = half2(position.xy);
    { result = float4(float2(fwidth_coarse(h)), 0, 1); return; }
}

func fineX<T : __BuiltinFloatingPointType>(v : T) -> T
{
    return ddx_fine(v);
}

[shader("fragment")]
entry_point fragGeneric([SystemValue("Position")] position : float4, [SystemValue("Target")] result : out float4)
{
    { result = float4(fineX(position.x), 0, 0, 1); return; }
}
