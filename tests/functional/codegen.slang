// Verify that functional operations specialize their callable values before target emission.

//TEST:SIMPLE: -target spirv-asm -entry computeMain -stage compute -experimental-feature -validate-ir -o functional.spv-asm

import slang.functional;

RWStructuredBuffer<int4> outputBuffer;

int quantize(float value)
{
    return int(value * 2.0);
}

[shader("compute")]
[numthreads(1, 1, 1)]
void computeMain()
{
    int baseValue = 1;
    Array<int, 4> arrayValue = Array<int, 4>((int index) => baseValue + index);
    let mappedArray = arrayValue.map((int value) => value + baseValue);

    float4 vectorValue = float4((int index) => float(index) + 0.5);
    let mappedVector = vectorValue.map(quantize);

    matrix<int, 2, 2> matrixValue =
        matrix<int, 2, 2>((int row, int column) => row * 2 + column);
    let mappedMatrix = matrixValue.map((int value) => value + baseValue);

    outputBuffer[0] = int4(
        mappedArray[0] + mappedMatrix[0][0],
        mappedArray[1] + mappedMatrix[0][1],
        mappedVector[2] + mappedMatrix[1][0],
        mappedVector[3] + mappedMatrix[1][1]);
}
