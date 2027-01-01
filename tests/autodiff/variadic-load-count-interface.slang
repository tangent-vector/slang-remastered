//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT:ubuffer(data=[3.0 0.0 0.0 0.0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface ITensor<T : IDifferentiable, let N : int> : IDifferentiable
{
    [Differentiable]
    func load<each TIndex>(indices : TIndex) -> T
        where TIndex == int
        where countof(TIndex) == N;
}

struct OutputTensor : IDifferentiable, ITensor<float, 2>
{
    typealias Differential = OutputTensor;

    var scale : float;

    [Differentiable]
    func load<each TIndex>(indices : TIndex) -> float
        where TIndex == int
        where countof(TIndex) == 2
    {
        return scale * outputBuffer[0] + float(countof(TIndex));
    }

    [Differentiable]
    static func dzero() -> Differential
    {
        var result : Differential;
        result.scale = 0.0;
        return result;
    }

    [Differentiable]
    static func dadd(left : Differential, right : Differential) -> Differential
    {
        var result : Differential;
        result.scale = left.scale + right.scale;
        return result;
    }
}

[Differentiable]
func load2D<TTensor : ITensor<float, 2>>(tensor : TTensor) -> float
{
    return tensor.load(1, 2);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var tensor : OutputTensor;
    tensor.scale = 2.0;

    var tangent : OutputTensor = OutputTensor.dzero();
    tangent.scale = 0.5;

    let result = fwd_diff(load2D<OutputTensor>)(diffPair(tensor, tangent));

    outputBuffer[1] = result.p;
    outputBuffer[2] = result.d;

    // CHECK: 8.0
    // CHECK: 1.5
}
