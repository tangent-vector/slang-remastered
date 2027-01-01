//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF): -output-using-type -render-feature double

// DXC narrows scalar `double` `modf` to `float` and crashes on double matrices, so we check
// double-precision results on the targets whose native operations support that precision.
// We form 16777217.5 in double precision from buffer inputs to prevent constant folding.
// Converting to `float` before splitting would lose both the fraction and the low integer bit.
//TEST_INPUT:ubuffer(data=[16777216.0 1.5], stride=4):name=inputBuffer
param inputBuffer : StructuredBuffer<float>;
//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=wholeParts
param wholeParts : RWStructuredBuffer<int>;
//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=fractionalParts
param fractionalParts : RWStructuredBuffer<float>;

// BUF: type: int32_t
// BUF-NEXT: 16777217
// BUF-NEXT: -16777217
// BUF-NEXT: 16777217
// BUF-NEXT: -16777217
// BUF-NEXT: 16777217
// BUF-NEXT: -16777217
// BUF-NEXT: 16777217
// BUF-NEXT: -16777217
// BUF: type: float
// BUF-NEXT: 0.5
// BUF-NEXT: -0.5
// BUF-NEXT: 0.5
// BUF-NEXT: -0.5
// BUF-NEXT: 0.5
// BUF-NEXT: -0.5
// BUF-NEXT: 0.5
// BUF-NEXT: -0.5

/// Write both parts of double-precision values that cannot be represented exactly as `float`.
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var x : double = double(inputBuffer[0]) + double(inputBuffer[1]);
    var scalarWhole : int;
    var scalarFraction : double = modf(x, scalarWhole);
    wholeParts[0] = scalarWhole;
    fractionalParts[0] = float(scalarFraction);
    scalarFraction = modf(-x, scalarWhole);
    wholeParts[1] = scalarWhole;
    fractionalParts[1] = float(scalarFraction);

    var vectorWhole : int2;
    var vectorFraction : double2 = modf(double2(x, -x), vectorWhole);
    for (var i : int = 0; i < 2; ++i)
    {
        wholeParts[2 + i] = vectorWhole[i];
        fractionalParts[2 + i] = float(vectorFraction[i]);
    }

    var matrixWhole : int2x2;
    var matrixFraction : double2x2 = modf(double2x2(x, -x, x, -x), matrixWhole);
    for (var row : int = 0; row < 2; ++row)
    {
        for (var col : int = 0; col < 2; ++col)
        {
            var i : int = 4 + row * 2 + col;
            wholeParts[i] = matrixWhole[row][col];
            fractionalParts[i] = float(matrixFraction[row][col]);
        }
    }
}
