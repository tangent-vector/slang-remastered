// Test that invalid types are rejected as entry-point return types.
//
// Covers the return-type side of:
//   #9429 DifferentialPair<T>
//   #9443 Atomic<T>
//   #9446 #9448 CoopVec<T, N>
//   #9449 CoopMat<...>
//   #9452 vector<bool> (SPIR-V)

//TEST:SIMPLE(diag=CHECK,non-exhaustive):-target spirv -entry atomicReturn -stage vertex
//TEST:SIMPLE(diag=DIFFPAIR,non-exhaustive):-target spirv -entry diffPairReturn -stage vertex
//TEST:SIMPLE(diag=COOPVEC,non-exhaustive):-target spirv -entry coopVecReturn -stage vertex
//TEST:SIMPLE(diag=COOPMAT,non-exhaustive):-target spirv -entry coopMatReturn -stage vertex
//TEST:SIMPLE(diag=VECBOOL,non-exhaustive):-target spirv -entry vecBoolReturn -stage vertex

import linalg;

// Atomic<T> as a return type
[shader("vertex")]
entry_point atomicReturn(result : out Atomic<int>)
//CHECK: Atomic is not a valid varying type
{
    { result = Atomic<int>(); return; }
}

// DifferentialPair<T> as a return type
[shader("vertex")]
entry_point diffPairReturn(result : out DifferentialPair<float>)
//DIFFPAIR: DifferentialPair/DifferentialPtrPair is not a valid varying type
{
    { result = DifferentialPair<float>(); return; }
}

// CoopVec<T, N> as a return type
[shader("vertex")]
entry_point coopVecReturn(result : out CoopVec<float, 4>)
//COOPVEC: CoopVec is not a valid varying type for this stage
{
    { result = CoopVec<float, 4>(); return; }
}

// CoopMat<...> as a return type
[shader("vertex")]
entry_point coopMatReturn(result : out linalg.CoopMat<float, MemoryScope.CrossDevice, 1, 1, linalg.CoopMatMatrixUse.MatrixA>)
//COOPMAT: CoopMat is not a valid varying type for this stage
{
    { result = linalg.CoopMat<float, MemoryScope.CrossDevice, 1, 1, linalg.CoopMatMatrixUse.MatrixA>(); return; }
}

// vector<bool> as a SPIR-V return type
[shader("vertex")]
entry_point vecBoolReturn(result : out vector<bool, 4>)
//VECBOOL: vector<bool> is not a valid SPIR-V varying type for this stage
{
    { result = vector<bool, 4>(); return; }
}
