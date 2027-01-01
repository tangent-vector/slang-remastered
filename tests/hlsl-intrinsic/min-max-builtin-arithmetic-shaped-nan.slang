//TEST:COMPARE_COMPUTE(targets=vk):

// HLSL/DXIL and SPIR-V's `NMin`/`NMax` return the numeric operand when exactly one input is NaN,
// and a NaN when both are NaNs. Runtime input prevents constant folding from hiding a difference
// between concrete calls, arithmetic-constrained calls, and `IFloat` witness dispatch. GLSL
// uses native `min`/`max` with target-dependent NaN behavior, so it is not run against this oracle.

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
//TEST_INPUT:ubuffer(data=[0x7fc00000], stride=4):name=inputBuffer
param outputBuffer : RWStructuredBuffer<int>;
param inputBuffer : StructuredBuffer<uint>;

func floatingMinimum<T : IFloat>(left : T, right : T) -> T
{
    return min(left, right);
}

func floatingMaximum<T : IFloat>(left : T, right : T) -> T
{
    return max(left, right);
}

func genericMinimum<T : __BuiltinArithmeticType>(left : T, right : T) -> T
{
    return min(left, right);
}

func genericMaximum<T : __BuiltinArithmeticType>(left : T, right : T) -> T
{
    return max(left, right);
}

func genericMinimum<T : __BuiltinArithmeticType, let N : int>(
    left : vector<T, N>,
    right : vector<T, N>) -> vector<T, N>
{
    return min(left, right);
}

func genericMaximum<T : __BuiltinArithmeticType, let N : int>(
    left : vector<T, N>,
    right : vector<T, N>) -> vector<T, N>
{
    return max(left, right);
}

func genericMinimum<
    T : __BuiltinArithmeticType,
    let R : int,
    let C : int,
    let L : MatrixLayoutMode>(
    left : matrix<T, R, C, L>,
    right : matrix<T, R, C, L>) -> matrix<T, R, C, L>
{
    return min(left, right);
}

func genericMaximum<
    T : __BuiltinArithmeticType,
    let R : int,
    let C : int,
    let L : MatrixLayoutMode>(
    left : matrix<T, R, C, L>,
    right : matrix<T, R, C, L>) -> matrix<T, R, C, L>
{
    return max(left, right);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var nanValue : float = asfloat(inputBuffer[0]);
    var nanMinimum : float2 = genericMinimum(float2(nanValue, 5.0), float2(3.0, nanValue));
    var nanMaximum : float2 = genericMaximum(float2(nanValue, -5.0), float2(7.0, nanValue));
    outputBuffer[0] = int(nanMinimum.x);
    outputBuffer[1] = int(nanMinimum.y);
    outputBuffer[2] = int(nanMaximum.x);
    outputBuffer[3] = int(nanMaximum.y);
    outputBuffer[4] = int(genericMinimum(nanValue, 3.0));
    outputBuffer[5] = int(genericMaximum(7.0, nanValue));

    var nanMatrixMinimum : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = genericMinimum(
        matrix<float, 2, 2, MatrixLayoutMode.RowMajor>(nanValue, 5.0, nanValue, 9.0),
        matrix<float, 2, 2, MatrixLayoutMode.RowMajor>(3.0, nanValue, 7.0, 8.0));
    var nanMatrixMaximum : matrix<float, 2, 2, MatrixLayoutMode.RowMajor> = genericMaximum(
        matrix<float, 2, 2, MatrixLayoutMode.RowMajor>(nanValue, -5.0, 7.0, nanValue),
        matrix<float, 2, 2, MatrixLayoutMode.RowMajor>(3.0, nanValue, nanValue, 8.0));
    outputBuffer[6] = int(nanMatrixMinimum[0][0]);
    outputBuffer[7] = int(nanMatrixMinimum[0][1]);
    outputBuffer[8] = int(nanMatrixMinimum[1][0]);
    outputBuffer[9] = int(nanMatrixMinimum[1][1]);
    outputBuffer[10] = int(nanMatrixMaximum[0][0]);
    outputBuffer[11] = int(nanMatrixMaximum[0][1]);
    outputBuffer[12] = int(nanMatrixMaximum[1][0]);
    outputBuffer[13] = int(nanMatrixMaximum[1][1]);
    outputBuffer[14] = int(isnan(genericMinimum(nanValue, nanValue)));
    outputBuffer[15] = int(isnan(genericMaximum(nanValue, nanValue)));
    outputBuffer[16] = int(min(3.0, nanValue));
    outputBuffer[17] = int(max(nanValue, 7.0));
    outputBuffer[18] = int(floatingMinimum(float2(nanValue, 5.0), float2(3.0, nanValue)).y);
    outputBuffer[19] = int(floatingMaximum(float2(nanValue, -5.0), float2(7.0, nanValue)).x);
    var columnMinimum : matrix<float, 2, 2, MatrixLayoutMode.ColumnMajor> = floatingMinimum(
        matrix<float, 2, 2, MatrixLayoutMode.ColumnMajor>(nanValue, 5.0, nanValue, 9.0),
        matrix<float, 2, 2, MatrixLayoutMode.ColumnMajor>(3.0, nanValue, 7.0, 8.0));
    outputBuffer[20] = int(columnMinimum[0][1]);
    outputBuffer[21] = int(columnMinimum[1][0]);
}
