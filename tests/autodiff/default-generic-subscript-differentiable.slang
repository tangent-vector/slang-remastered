//TEST:INTERPRET(filecheck=CHECK):

interface IGenericDifferentiableMethod
{
    [Differentiable]
    static func something<TMarker>(x : float) -> float;
}

struct GenericDifferentiableMethodImpl : IGenericDifferentiableMethod
{
    [Differentiable]
    static func something<TMarker>(x : float) -> float
    {
        return x * 2.0f;
    }
}

func readThroughGenericInterfaceMethod<TImpl : IGenericDifferentiableMethod>(x : float) -> float
{
    return TImpl.something<int>(x);
}

interface ITensor<T : IDifferentiable, let D : int> : IDifferentiable
{
    [Differentiable]
    func load<each TIndex>(indices : TIndex) -> T
        where TIndex == int
        where countof(TIndex) == D;

    subscript<each TIndex>(indices : TIndex) -> T
        where TIndex == int
        where countof(TIndex) == D
    {
        [Differentiable]
        get { return load(indices); }
    }
}

struct Tensor<T : IDifferentiable, let N : int> : IDifferentiable, ITensor<T, N>
    where T.Differential == T
{
    typealias Differential = Tensor<T, N>;

    var value : T;

    [Differentiable]
    func load<each TIndex>(indices : TIndex) -> T
        where TIndex == int
        where countof(TIndex) == N
    {
        return value;
    }

    [Differentiable]
    static func dzero() -> Differential
    {
        var result : Differential;
        result.value = T.dzero();
        return result;
    }

    [Differentiable]
    static func dadd(left : Differential, right : Differential) -> Differential
    {
        var result : Differential;
        result.value = T.dadd(left.value, right.value);
        return result;
    }
}

[Differentiable]
func readThroughDefaultSubscript(tensor : Tensor<float, 2>) -> float
{
    return tensor[0, 1] * tensor[1, 0];
}

param outputBuffer : RWStructuredBuffer<float>;

func main()
{
    let methodValue = readThroughGenericInterfaceMethod<GenericDifferentiableMethodImpl>(4.0f);

    var tensor : Tensor<float, 2>;
    tensor.value = 3.0f;

    var tangent = Tensor<float, 2>.dzero();
    tangent.value = 1.0f;
    let fwdPair = fwd_diff(readThroughDefaultSubscript)(diffPair(tensor, tangent));

    var pair = diffPair(tensor, Tensor<float, 2>.dzero());
    bwd_diff(readThroughDefaultSubscript)(pair, 1.0f);

    printf("%f\n", methodValue);
    printf("%f\n", fwdPair.p);
    printf("%f\n", fwdPair.d);
    printf("%f\n", pair.d.value);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var tensor : Tensor<float, 2>;
    tensor.value = 3.0f;

    var tangent = Tensor<float, 2>.dzero();
    tangent.value = 1.0f;
    let fwdPair = fwd_diff(readThroughDefaultSubscript)(diffPair(tensor, tangent));

    var pair = diffPair(tensor, Tensor<float, 2>.dzero());
    bwd_diff(readThroughDefaultSubscript)(pair, 1.0f);

    outputBuffer[0] = fwdPair.d + pair.d.value;
}

// CHECK: 8.000000
// CHECK: 9.000000
// CHECK: 6.000000
// CHECK: 6.000000
