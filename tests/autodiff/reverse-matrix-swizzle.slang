//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Test that backward differentiation works correctly when a matrix is
// accessed exclusively through _XY member swizzles (e.g. _11, _12, _21, _22),
// without any direct use of vector types.

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[Differentiable]
func inverse2x2Sum(matrix : float2x2) -> float
{
    // Compute inverse via _XY swizzle access only.
    let determinant : float = matrix._11 * matrix._22 - matrix._12 * matrix._21;
    let reciprocalDeterminant : float = 1.0 / determinant;

    var inverseMatrix : float2x2;
    inverseMatrix._11 = matrix._22 * reciprocalDeterminant;
    inverseMatrix._12 = -matrix._12 * reciprocalDeterminant;
    inverseMatrix._21 = -matrix._21 * reciprocalDeterminant;
    inverseMatrix._22 = matrix._11 * reciprocalDeterminant;

    // Return sum of all inverse entries, using _XY swizzles to read the result.
    return inverseMatrix._11 + inverseMatrix._12 + inverseMatrix._21 + inverseMatrix._22;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // M = [[1, 2], [3, 5]], det = 1*5 - 2*3 = -1
    // inverse = [[-5, 2], [3, -1]], sum = -1
    var m : float2x2 = float2x2(1.0, 2.0, 3.0, 5.0);
    var dpM : DifferentialPair<float2x2> = diffPair(m);

    __bwd_diff(inverse2x2Sum)(dpM, 1.0);

    // Expected gradients: dL/da = -6, dL/db = 4, dL/dc = 3, dL/dd = -2
    outputBuffer[0] = dpM.d._11; // CHECK: -6.0
    outputBuffer[1] = dpM.d._12; // CHECK: 4.0
    outputBuffer[2] = dpM.d._21; // CHECK: 3.0
    outputBuffer[3] = dpM.d._22; // CHECK: -2.0

    // Also verify the forward value is correct (sum of inverse = -1).
    outputBuffer[4] = inverse2x2Sum(m); // CHECK: -1.0
}
