//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct ValueHolder : IDifferentiable
{
    var value : float;

    property Value : float
    {
        [Differentiable]
        get
        {
            return value;
        }
    }
}

[Differentiable]
func square(valueHolder : ValueHolder) -> float
{
    return valueHolder.Value * valueHolder.Value;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var valueHolder : ValueHolder = ValueHolder(3.0);
    var valueHolderDifferential : ValueHolder.Differential = ValueHolder.Differential(1.0);
    let result = fwd_diff(square)(
        DifferentialPair<ValueHolder>(valueHolder, valueHolderDifferential));

    var valueHolderPair = diffPair(valueHolder);
    bwd_diff(square)(valueHolderPair, 1.0);

    outputBuffer[0] = result.p; // CHECK: 9.0
    outputBuffer[1] = result.d; // CHECK: 6.0
    outputBuffer[2] = valueHolderPair.d.value; // CHECK: 6.0
}
