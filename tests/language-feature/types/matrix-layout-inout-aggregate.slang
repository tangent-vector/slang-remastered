//TEST:COMPARE_COMPUTE(targets=all):-output-using-type -Xslang -matrix-layout-row-major
//TEST:COMPARE_COMPUTE(targets=all):-output-using-type -Xslang -matrix-layout-column-major

// Exercise both out and inout aggregate copies with a matrix layout different from the target
// default. The nested array also checks that the call's complete value type is considered.
// Unrolling exposes constant component indices, which trigger DXC's faulty parameter copying.
// The assembly checks use optimization so the resulting logical elements appear as constants.

// ASM-ROW: @dx.op.bufferStore.i32({{.*}} i32 7, i32 0, i32 7,
// ASM-COLUMN: @dx.op.bufferStore.i32({{.*}} i32 1, i32 0, i32 1,

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

typealias RowMatrix = matrix<float, 2, 3, MatrixLayoutMode.RowMajor>;
typealias ColumnMatrix = matrix<float, 2, 3, MatrixLayoutMode.ColumnMajor>;

struct MixedMatrices
{
    var row : RowMatrix;
    var column : ColumnMatrix;
}

struct MatrixArray
{
    var values : MixedMatrices[1];
}

func fillMatrices(value : out MixedMatrices)
{
    [ForceUnroll] for (var row : int = 0; row < 2; ++row)
    [ForceUnroll] for (var column : int = 0; column < 3; ++column)
    {
        value.row[row][column] = row * 3 + column;
        value.column[row][column] = 6 + row * 3 + column;
    }
}

func incrementMatrices(value : inout MatrixArray)
{
    [ForceUnroll] for (var row : int = 0; row < 2; ++row)
    [ForceUnroll] for (var column : int = 0; column < 3; ++column)
    {
        value.values[0].row[row][column] += 10 * (row + 1) + column;
        value.values[0].column[row][column] += 20 * (row + 1) + column;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var matrices : MatrixArray;
    fillMatrices(matrices.values[0]);
    [ForceUnroll] for (var row : int = 0; row < 2; ++row)
    [ForceUnroll] for (var column : int = 0; column < 3; ++column)
    {
        var index : int = row * 3 + column;
        outputBuffer[index] = int(matrices.values[0].row[row][column]);
        outputBuffer[6 + index] = int(matrices.values[0].column[row][column]);
    }

    incrementMatrices(matrices);
    [ForceUnroll] for (var row : int = 0; row < 2; ++row)
    [ForceUnroll] for (var column : int = 0; column < 3; ++column)
    {
        var index : int = row * 3 + column;
        outputBuffer[12 + index] = int(matrices.values[0].row[row][column]);
        outputBuffer[18 + index] = int(matrices.values[0].column[row][column]);
    }
}
