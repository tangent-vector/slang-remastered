//TEST:SIMPLE(diag=diag,exit-code=0): -target spirv

// Regression test for #8753 (positive cases).
//
// These vertex shapes should NOT warn:
//  * Direct return with SV_Position semantic on the function
//  * Struct return with an SV_Position-tagged field
//  * `out`-parameter SV_Position
//  * Indexed semantic (`SV_Position0`)
//  * Nested struct that contains an SV_Position-tagged field
//  * Void return with no out parameters (e.g. GLSL-style entry points
//    that write `gl_Position` via a global)

[shader("vertex")]
entry_point directReturn([SystemValue("VertexID")] vid : uint, [SystemValue("Position")] result : out float4)
{
    { result = float4(0, 0, 0, 1); return; }
}

struct VSOutput
{
    [SystemValue("Position")] var pos : float4;
}

[shader("vertex")]
entry_point structReturn([SystemValue("VertexID")] vid : uint, result : out VSOutput)
{
    var o : VSOutput;
    o.pos = float4(0, 0, 0, 1);
    { result = o; return; }
}

[shader("vertex")]
entry_point outParam([SystemValue("VertexID")] vid : uint, [SystemValue("Position")] pos : out float4)
{
    pos = float4(0, 0, 0, 1);
}

struct VSOutputIndexed
{
    [SystemValue("Position", 0)] var pos : float4;
}

[shader("vertex")]
entry_point indexedSemantic([SystemValue("VertexID")] vid : uint, result : out VSOutputIndexed)
{
    var o : VSOutputIndexed;
    o.pos = float4(0, 0, 0, 1);
    { result = o; return; }
}

struct InnerOut
{
    [SystemValue("Position")] var pos : float4;
}

struct OuterOut
{
    var color : float3;
    var inner : InnerOut;
}

[shader("vertex")]
entry_point nestedStruct([SystemValue("VertexID")] vid : uint, result : out OuterOut)
{
    var o : OuterOut;
    o.color = float3(0, 0, 0);
    o.inner.pos = float4(0, 0, 0, 1);
    { result = o; return; }
}

[shader("vertex")]
entry_point noOutputs([SystemValue("VertexID")] vid : uint)
{
}
