// Test that a struct inheriting from another struct is rejected as an
// entry-point varying on the targets where it used to crash the compiler
// (issue #12463).
//
// On SPIR-V and GLSL every varying use is rejected: inputs, outputs, and
// structs nested inside another varying struct. On Metal and WGSL only
// inputs are rejected, because outputs already compile correctly there.

//TEST:SIMPLE(diag=SPV_IN,non-exhaustive):-target spirv -entry fragmentInput
//TEST:SIMPLE(diag=SPV_OUT,non-exhaustive):-target spirv -entry vertexOutput
//TEST:SIMPLE(diag=SPV_NESTED,non-exhaustive):-target spirv -entry nestedInput

struct Base
{
    var a : float4;
}

struct Derived : Base
{
    var b : float4;
}

struct Outer
{
    var d : Derived;
    var c : float4;
}

[shader("fragment")]
entry_point fragmentInput(i : Derived, [SystemValue("Target")] result : out float4)
//SPV_IN: a struct that inherits from another struct is not a valid varying type
//GLSL_IN: a struct that inherits from another struct is not a valid varying type
//METAL_IN: a struct that inherits from another struct is not a valid varying input type
{
    { result = i.a + i.b; return; }
}

struct VertexOut : Base
{
    [SystemValue("Position")] var pos : float4;
}

[shader("vertex")]
entry_point vertexOutput(p : float4, result : out VertexOut)
//SPV_OUT: a struct that inherits from another struct is not a valid varying type
{
    var o : VertexOut;
    o.a = p;
    o.pos = p;
    { result = o; return; }
}

[shader("fragment")]
entry_point nestedInput(i : Outer, [SystemValue("Target")] result : out float4)
//SPV_NESTED: a struct that inherits from another struct is not a valid varying type
//WGSL_IN: a struct that inherits from another struct is not a valid varying input type
{
    { result = i.d.a + i.d.b + i.c; return; }
}
