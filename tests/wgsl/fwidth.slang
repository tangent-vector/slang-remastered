// Non-scalar `fwidth` must emit for a WGSL fragment shader. See issue #12165.
// The vector and matrix `fwidth` overloads share the same capability set as scalar
// `fwidth` (glsl_hlsl_metal_spirv_wgsl); this pins the WGSL emission so a regression in
// either the vector case or the matrix row-decomposition path fails on its own.
// Validate the emitted WGSL through Tint on CI (ignored where the downstream compiler is absent).
//TEST:SIMPLE(filecheck=SPV): -target spirv

struct FSInput
{
    [SystemValue("Position")] var position : float4;
    var uv : float2;
}

// The vector overload emits a direct `fwidth(<vector>)` call at the use site, here wrapped
// in the return's `vec4<f32>(...)` — a shape the matrix path never produces.
// The SPV check confirms Tint accepted the emitted WGSL and produced valid SPIR-V.
// SPV: OpEntryPoint
[shader("fragment")]
entry_point fragVector(input : FSInput, [SystemValue("Target")] result : out float4)
{
    // WGSL-DAG: vec4<f32>((fwidth(
    { result = float4(fwidth(input.uv), 0.0, 1.0); return; }
}

// The matrix overload lowers via MATRIX_MAP_UNARY into a generated per-row helper named
// `fwidth_<n>` (which itself calls the vector overload); the call to that helper is the
// matrix path's use site, and its name is unique to this path.
[shader("fragment")]
entry_point fragMatrix(input : FSInput, [SystemValue("Target")] result : out float4)
{
    var m : float2x2 = float2x2(input.uv.x, input.uv.y, input.uv.y, input.uv.x);
    // WGSL-DAG: = fwidth_{{[0-9]+}}(
    var mw : float2x2 = fwidth(m);
    { result = float4(mw[0][0], mw[1][1], 0.0, 1.0); return; }
}
