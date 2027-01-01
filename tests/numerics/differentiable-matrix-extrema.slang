//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -Xslang -experimental-feature
//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -entry codegenMain -stage compute -experimental-feature

// Verify that differentiable generic matrix extrema use the layout-preserving shaped adapters.

// CHECK: type: float
// CHECK-NEXT: 1.0
// CHECK-NEXT: 2.0
// CHECK-NEXT: 4.0
// CHECK-NEXT: 2.0
// CHECK-NEXT: 10.0
// CHECK-NEXT: 2.0
// CHECK-NEXT: 3.0
// CHECK-NEXT: 40.0
// CHECK-NEXT: 3.0
// CHECK-NEXT: 4.0
// CHECK-NEXT: 5.0
// CHECK-NEXT: 6.0
// CHECK-NEXT: 1.0
// CHECK-NEXT: 20.0
// CHECK-NEXT: 30.0
// CHECK-NEXT: 4.0
// CHECK-NEXT: 1.0
// CHECK-NEXT: 0.0
// CHECK-NEXT: 0.0
// CHECK-NEXT: 1.0

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer

// HLSL-DAG: return min(left_{{[0-9]+}}, right_{{[0-9]+}});
// HLSL-DAG: return max(left_{{[0-9]+}}, right_{{[0-9]+}});

// SPIRV-DAG: %[[V2_FLOAT:[A-Za-z0-9_]+]] = OpTypeVector %float 2
// SPIRV-DAG: OpExtInst %[[V2_FLOAT]] {{.*}} NMin
// SPIRV-DAG: OpExtInst %[[V2_FLOAT]] {{.*}} NMax

import slang.numerics.differentiable;

[Differentiable]
func genericMinimum<T : IDifferentiableRealOrderingFunctions>(left : T, right : T) -> T
{
    return min(left, right);
}

[Differentiable]
func genericMaximum<T : IDifferentiableRealOrderingFunctions>(left : T, right : T) -> T
{
    return max(left, right);
}

typealias Matrix = matrix<float, 2, 2, MatrixLayoutMode.RowMajor>;

[Differentiable]
func matrixMinimum(left : Matrix, right : Matrix) -> Matrix
{
    return genericMinimum(left, right);
}

[Differentiable]
func matrixMaximum(left : Matrix, right : Matrix) -> Matrix
{
    return genericMaximum(left, right);
}

param outputBuffer : RWStructuredBuffer<float>;
param codegenOutput : RWStructuredBuffer<Matrix>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point codegenMain()
{
    var left : Matrix = Matrix(1.0, 4.0, 5.0, 2.0);
    var right : Matrix = Matrix(3.0, 2.0, 4.0, 6.0);
    codegenOutput[0] = genericMinimum(left, right);
    codegenOutput[1] = genericMaximum(left, right);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var left : Matrix = Matrix(1.0, 4.0, 5.0, 2.0);
    var right : Matrix = Matrix(3.0, 2.0, 4.0, 6.0);
    var leftTangent : Matrix = Matrix(10.0, 20.0, 30.0, 40.0);
    var rightTangent : Matrix = Matrix(1.0, 2.0, 3.0, 4.0);

    let minimumResult = fwd_diff(matrixMinimum)(
        diffPair(left, leftTangent), diffPair(right, rightTangent));
    let maximumResult = fwd_diff(matrixMaximum)(
        diffPair(left, leftTangent), diffPair(right, rightTangent));

    [ForceUnroll]
    for (var row : int = 0; row < 2; ++row)
    {
        [ForceUnroll]
        for (var column : int = 0; column < 2; ++column)
        {
            var index : int = row * 2 + column;
            outputBuffer[index] = minimumResult.p[row][column];
            outputBuffer[index + 4] = minimumResult.d[row][column];
            outputBuffer[index + 8] = maximumResult.p[row][column];
            outputBuffer[index + 12] = maximumResult.d[row][column];
        }
    }

    var minimumLeft = diffPair(left, Matrix(0.0));
    var minimumRight = diffPair(right, Matrix(0.0));
    bwd_diff(matrixMinimum)(minimumLeft, minimumRight, Matrix(1.0));
    outputBuffer[16] = minimumLeft.d[0][0];
    outputBuffer[17] = minimumRight.d[0][0];

    var maximumLeft = diffPair(left, Matrix(0.0));
    var maximumRight = diffPair(right, Matrix(0.0));
    bwd_diff(matrixMaximum)(maximumLeft, maximumRight, Matrix(1.0));
    outputBuffer[18] = maximumLeft.d[0][0];
    outputBuffer[19] = maximumRight.d[0][0];
}
