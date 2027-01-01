//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct ValueHolder<T : IDifferentiable & IFloat, let Scale : int> : IDifferentiable
    where T.Differential == T
{
    var value : T;

    property Value : T
    {
        [Differentiable]
        get
        {
            return value * T(Scale);
        }
    }
}

[Differentiable]
func square<T : IDifferentiable & IFloat, let Scale : int>(valueHolder : ValueHolder<T, Scale>) -> T
    where T.Differential == T
{
    return valueHolder.Value * valueHolder.Value;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var valueHolder : ValueHolder<float, 2> = ValueHolder<float, 2>(3.0);
    var valueHolderDifferential : ValueHolder<float, 2>.Differential = ValueHolder<float, 2>.Differential(1.0);
    let result = fwd_diff(square<float, 2>)(
        DifferentialPair<ValueHolder<float, 2>>(valueHolder, valueHolderDifferential));

    var valueHolderPair = diffPair(valueHolder);
    bwd_diff(square<float, 2>)(valueHolderPair, 1.0);

    outputBuffer[0] = result.p; // CHECK: 36.0
    outputBuffer[1] = result.d; // CHECK: 24.0
    outputBuffer[2] = valueHolderPair.d.value; // CHECK: 24.0
}
