// Test that half-typed varying parameters legalize correctly for
// SPIRV. Slang's varying-param legalization has a sub-word (half /
// int16 / uint16) code path that's distinct from the int / float
// path; this test exercises a vertex / fragment varying chain
// using half values to ensure the SPIRV legalization keeps the
// 16-bit type intact (or correctly widens via the documented
// rules) instead of crashing or silently dropping.

//TEST:SIMPLE(filecheck=CHECK_VERT): -target spirv-asm -entry vertMain -stage vertex
//TEST:SIMPLE(filecheck=CHECK_FRAG): -target spirv-asm -entry fragMain -stage fragment

struct VOut
{
    var color : half3;
    [SystemValue("Position")] var position : float4;
}

[shader("vertex")]
entry_point vertMain(pos : float3, inColor : half3, result : out VOut)
{
    var o : VOut;
    o.color = inColor;
    o.position = float4(pos, 1.0);
    { result = o; return; }
}

struct FOut
{
    [SystemValue("Target", 0)] var color : float4;
}

[shader("fragment")]
entry_point fragMain(c : half3, result : out FOut)
{
    var o : FOut;
    o.color = float4(float3(c), 1.0);
    { result = o; return; }
}

// SPIRV must declare the Float16 capability and use the OpTypeFloat
// 16 instruction for the half-typed varying.
// CHECK_VERT: OpEntryPoint Vertex
// CHECK_VERT: OpTypeFloat 16

// Same on the fragment side — the half varying input must round-
// trip as a 16-bit float type.
// CHECK_FRAG: OpEntryPoint Fragment
// CHECK_FRAG: OpTypeFloat 16
