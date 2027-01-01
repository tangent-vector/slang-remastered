// Test that invalid types inside struct fields / array elements are detected
// recursively, including when the struct is a generic instantiation. Exercises
// multiple rule predicates through the recursive paths so a bug that affects
// one predicate shape but not another is caught.

//TEST:SIMPLE(diag=DIFFSTRUCT,non-exhaustive):-target spirv -entry structParam -stage vertex
//TEST:SIMPLE(diag=ATOMICSTRUCT,non-exhaustive):-target spirv -entry atomicStructParam -stage vertex
//TEST:SIMPLE(diag=GENERIC,non-exhaustive):-target spirv -entry genericStructParam -stage vertex
//TEST:SIMPLE(diag=DIFFARRAY,non-exhaustive):-target spirv -entry arrayParam -stage vertex
//TEST:SIMPLE(diag=MATARRAY,non-exhaustive):-target spirv -entry matrixArrayParam -stage vertex

// --- Struct field recursion: DifferentialPair ---
struct BadFields
{
    var a : float;
    var bad : DifferentialPair<float>;
}

[shader("vertex")]
entry_point structParam(b : BadFields, [SystemValue("Position")] result : out float4)
//DIFFSTRUCT: DifferentialPair/DifferentialPtrPair is not a valid varying type
{
    { result = float4(0); return; }
}

// --- Struct field recursion: Atomic (different predicate shape) ---
struct AtomicField
{
    var a : float;
    var count : Atomic<int>;
}

[shader("vertex")]
entry_point atomicStructParam(b : AtomicField, [SystemValue("Position")] result : out float4)
//ATOMICSTRUCT: Atomic is not a valid varying type
{
    { result = float4(0); return; }
}

// --- Generic struct with substitution ---
struct Wrapper<T>
{
    var x : T;
}

// Invalid type hidden behind a generic struct parameter substitution.
// This previously escaped validation because field types were taken from the
// declaration without applying substitutions.
[shader("vertex")]
entry_point genericStructParam(w : Wrapper<DifferentialPair<float>>, [SystemValue("Position")] result : out float4)
//GENERIC: DifferentialPair/DifferentialPtrPair is not a valid varying type
{
    { result = float4(0); return; }
}

// --- Array element recursion: DifferentialPair ---
[shader("vertex")]
entry_point arrayParam(arr : DifferentialPair<float>[4], [SystemValue("Position")] result : out float4)
//DIFFARRAY: DifferentialPair/DifferentialPtrPair is not a valid varying type
{
    { result = float4(0); return; }
}

// --- Array element recursion: out-of-range matrix (different predicate) ---
[shader("vertex")]
entry_point matrixArrayParam(arr : matrix<float, 5, 5>[2], [SystemValue("Position")] result : out float4)
//MATARRAY: matrix row and column counts must be between 1 and 4
{
    { result = float4(0); return; }
}
