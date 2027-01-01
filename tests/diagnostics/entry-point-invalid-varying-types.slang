// Test that invalid types are rejected as entry-point varying parameters.
//
// Covers the parameter side of:
//   #9429 DifferentialPair<T>
//   #9443 Atomic<T>
//   #9446 CoopVec<T, 0>  (zero-sized)
//   #9448 CoopVec<T, N>  (general)

//TEST:SIMPLE(diag=CHECK,non-exhaustive):-target spirv -entry diffPairParam -stage vertex
//TEST:SIMPLE(diag=DIFFPTR,non-exhaustive):-target spirv -entry diffPtrPairParam -stage vertex
//TEST:SIMPLE(diag=ATOMIC,non-exhaustive):-target spirv -entry atomicParam -stage vertex
//TEST:SIMPLE(diag=COOPVEC,non-exhaustive):-target spirv -entry coopVecParam -stage vertex
//TEST:SIMPLE(diag=COOPVEC0,non-exhaustive):-target spirv -entry coopVecZeroParam -stage vertex

// DifferentialPair<T> as a varying parameter
[shader("vertex")]
entry_point diffPairParam(dp : DifferentialPair<float>, [SystemValue("Position")] result : out float4)
//CHECK: DifferentialPair/DifferentialPtrPair is not a valid varying type
{
    { result = float4(0); return; }
}

// A user-defined type that conforms to IDifferentiablePtrType, so we can
// exercise the sibling DifferentialPtrPairType branch of the match predicate.
struct DPtrFloat : IDifferentiablePtrType
{
    typealias Differential = DPtrFloat;
    var ptr : float*;
}

// DifferentialPtrPair<T> as a varying parameter (backward-mode autodiff type)
[shader("vertex")]
entry_point diffPtrPairParam(dp : DifferentialPtrPair<DPtrFloat>, [SystemValue("Position")] result : out float4)
//DIFFPTR: DifferentialPair/DifferentialPtrPair is not a valid varying type
{
    { result = float4(0); return; }
}

// Atomic<T> as a varying parameter
[shader("vertex")]
entry_point atomicParam(a : Atomic<int>, [SystemValue("Position")] result : out float4)
//ATOMIC: Atomic is not a valid varying type
{
    { result = float4(0); return; }
}

// CoopVec<T, N> as a varying parameter (general case, issue #9448)
[shader("vertex")]
entry_point coopVecParam(v : CoopVec<float, 4>, [SystemValue("Position")] result : out float4)
//COOPVEC: CoopVec is not a valid varying type for this stage
{
    { result = float4(0); return; }
}

// CoopVec<T, 0> as a varying parameter (zero-sized case, issue #9446)
[shader("vertex")]
entry_point coopVecZeroParam(v : CoopVec<int, 0>, [SystemValue("Position")] result : out float4)
//COOPVEC0: CoopVec is not a valid varying type for this stage
{
    { result = float4(0); return; }
}
