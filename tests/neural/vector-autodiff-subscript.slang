// Test automatic differentiation through the subscript getter and setter of both vector
// implementations.
//
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUFFER):-xslang -experimental-feature -output-using-type

import slang.neural;

//TEST_INPUT: ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=testResult
param testResult : RWStructuredBuffer<uint>;

@Compile let VectorSize : int = 3;
@Compile let SubgroupSize : int = 32;

typealias TestShMemSize = SharedMemorySize<
    float,
    TargetEnum.CUDA,
    ExecutionMode.Training,
    SubgroupSize,
    1,
    VectorSize,
    VectorSize>;
typealias InlineTestVector = InlineVector<float, VectorSize>;
typealias WaveTangledTestVector =
    WaveTangledVector<float, TestShMemSize, VectorSize, SubgroupSize, 1>;

[Differentiable]
func readElement<Vector>(value : Vector) -> float
    where Vector : IVector<float>
{
    return value[1];
}

[Differentiable]
func writeElement<Vector>(value : Vector, newValue : float) -> Vector
    where Vector : IVector<float>
{
    var value : Vector = value;
    value[1] = newValue;
    return value;
}

func testVectorAutodiffSubscript<Vector>(
    value : DifferentialPair<Vector>,
    zero : Vector.Differential,
    dOutput : Vector.Differential) -> bool[4]
    where Vector : IVector<float>
{
    var results : bool[4];

    let getterForwardResult = fwd_diff(readElement<Vector>)(value);
    results[0] = getterForwardResult.p == 2.0 && getterForwardResult.d == 3.0;

    var getterBackwardValue = DifferentialPair<Vector>(value.p, zero);
    bwd_diff(readElement<Vector>)(getterBackwardValue, 1.0);
    let getterBackwardDiff = getterBackwardValue.d;
    results[1] = getterBackwardDiff[0] == 0.0 &&
                 getterBackwardDiff[1] == 1.0 &&
                 getterBackwardDiff[2] == 0.0;

    let setterForwardResult = fwd_diff(writeElement<Vector>)(value, diffPair(4.0, 7.0));
    let setterForwardDiff = setterForwardResult.d;
    results[2] = setterForwardResult.p[0] == 1.0 &&
                 setterForwardResult.p[1] == 4.0 &&
                 setterForwardResult.p[2] == 3.0 &&
                 setterForwardDiff[0] == 2.0 &&
                 setterForwardDiff[1] == 7.0 &&
                 setterForwardDiff[2] == 5.0;

    var setterBackwardValue = DifferentialPair<Vector>(value.p, zero);
    var newValue = diffPair(4.0);
    bwd_diff(writeElement<Vector>)(setterBackwardValue, newValue, dOutput);
    let setterBackwardDiff = setterBackwardValue.d;
    results[3] = setterBackwardDiff[0] == 2.0 &&
                 setterBackwardDiff[1] == 0.0 &&
                 setterBackwardDiff[2] == 5.0 &&
                 newValue.d == 3.0;

    return results;
}

[shader("compute")]
[numthreads(SubgroupSize, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint)
{
    var data : float[VectorSize] = float[VectorSize](1.0, 2.0, 3.0);
    var dData : float[VectorSize] = float[VectorSize](2.0, 3.0, 5.0);
    var dOutputData : float[VectorSize] = float[VectorSize](2.0, 3.0, 5.0);

    let inlineResults = testVectorAutodiffSubscript<InlineTestVector>(
        diffPair(InlineTestVector(data), InlineTestVector(dData)),
        InlineTestVector(),
        InlineTestVector(dOutputData));
    let waveTangledResults = testVectorAutodiffSubscript<WaveTangledTestVector>(
            diffPair(WaveTangledTestVector(data), WaveTangledTestVector(dData)),
            WaveTangledTestVector(),
            WaveTangledTestVector(dOutputData));

    var results : bool[8];
    for (var i : int = 0; i < 4; i++)
    {
        results[i] = WaveActiveAllTrue(inlineResults[i]);
        results[i + 4] = WaveActiveAllTrue(waveTangledResults[i]);
    }

    if (tid == 0)
    {
        for (var i : int = 0; i < 8; i++)
            testResult[i] = uint(results[i]);
    }

    // BUFFER: 1
    // BUFFER-NEXT: 1
    // BUFFER-NEXT: 1
    // BUFFER-NEXT: 1
    // BUFFER-NEXT: 1
    // BUFFER-NEXT: 1
    // BUFFER-NEXT: 1
    // BUFFER-NEXT: 1
}
