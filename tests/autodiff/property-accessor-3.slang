//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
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

        [Differentiable]
        set
        {
            value = newValue;
        }
    }
}

[Differentiable]
func scaleAndStore(valueHolder : ValueHolder, factor : float) -> ValueHolder
{
    var valueHolder : ValueHolder = valueHolder;
    valueHolder.Value = valueHolder.Value * factor;
    return valueHolder;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var valueHolder : ValueHolder = ValueHolder(3.0);
    var valueHolderDifferential : ValueHolder.Differential = ValueHolder.Differential(1.0);
    // Forward mode differentiates the getter, multiplication, and setter together:
    // (3 + 1d) * (4 + 2d) = 12 + 10d.
    let result = fwd_diff(scaleAndStore)(
        DifferentialPair<ValueHolder>(valueHolder, valueHolderDifferential),
        diffPair(4.0, 2.0));

    // With an output differential of 5, reverse mode sends 4 * 5 to the original stored
    // value and 3 * 5 to the factor that supplied the value written through the setter.
    var valueHolderPair = diffPair(valueHolder);
    var factorPair = diffPair(4.0);
    var outputDifferential : ValueHolder.Differential = ValueHolder.Differential(5.0);
    bwd_diff(scaleAndStore)(valueHolderPair, factorPair, outputDifferential);

    outputBuffer[0] = result.p.value; // CHECK: 12.0
    outputBuffer[1] = result.d.value; // CHECK: 10.0
    outputBuffer[2] = valueHolderPair.d.value; // CHECK: 20.0
    outputBuffer[3] = factorPair.d; // CHECK: 15.0
}
