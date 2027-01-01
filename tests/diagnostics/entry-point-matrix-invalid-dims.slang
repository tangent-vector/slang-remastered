// Entry-point coverage for issue #9450: invalid matrix row/column counts.
// The matrix-dimension check fires at entry-point varying sites only; out-of-
// range matrix types can still be declared and used internally on targets
// that can support them.

//TEST:SIMPLE(diag=PARAM,non-exhaustive):-target spirv -entry matDimParam -stage vertex
//TEST:SIMPLE(diag=RET,non-exhaustive):-target spirv -entry matDimReturn -stage vertex
//TEST:SIMPLE(diag=FIELD,non-exhaustive):-target spirv -entry matDimField -stage vertex
//TEST:SIMPLE(diag=ZERO,non-exhaustive):-target spirv -entry matDimZero -stage vertex

// R=4, C=5 (from issue #9450 reproducer)
[shader("vertex")]
entry_point matDimParam(m : matrix<float, 4, 5>, [SystemValue("Position")] result : out float4)
//PARAM: matrix row and column counts must be between 1 and 4
{
    { result = float4(0); return; }
}

// Return-type variant
[shader("vertex")]
entry_point matDimReturn(result : out matrix<float, 4, 5>)
//RET: matrix row and column counts must be between 1 and 4
{
    { result = matrix<float, 4, 5>(); return; }
}

// Struct field with bad matrix dimensions reached through varying recursion
struct BadMat
{
    var m : matrix<float, 5, 5>;
}

[shader("vertex")]
entry_point matDimField(b : BadMat, [SystemValue("Position")] result : out float4)
//FIELD: matrix row and column counts must be between 1 and 4
{
    { result = float4(0); return; }
}

// Boundary: R=0 is out of range on the low end.
[shader("vertex")]
entry_point matDimZero(m : matrix<float, 0, 1>, [SystemValue("Position")] result : out float4)
//ZERO: matrix row and column counts must be between 1 and 4
{
    { result = float4(0); return; }
}

// Boundary: R=1, C=4 and R=4, C=1 are valid and must not trip the rule. This case targets HLSL
// because SPIR-V rejects matrices with one row or column (E39999), which is a different rule.
struct BoundsMat
{
    var rowVec : matrix<float, 1, 4>;
    var colVec : matrix<float, 4, 1>;
    var full : matrix<float, 4, 4>;
}

[shader("vertex")]
entry_point matDimBounds(b : BoundsMat, [SystemValue("Position")] result : out float4)
{
    { result = b.full[0]; return; }
}
// BOUNDS-NOT: E38050
// BOUNDS-NOT: E38051
// BOUNDS-NOT: matrix row and column counts
