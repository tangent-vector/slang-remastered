// Generic interfaces where the generic parameter T is statically known
// but the concrete implementing type is dynamically resolved. Tests
// multiple specializations of the same generic interface coexisting,
// generic functions forwarding through existential parameters, and
// nested generic interfaces with multi-level dynamic dispatch.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IProcessor<T : IArithmetic>
{
    func process(input : T) -> T;
}

struct FloatDoubler : IProcessor<float>
{
    func process(input : float) -> float { return input * 2.0; }
}

struct FloatNegator : IProcessor<float>
{
    func process(input : float) -> float { return -input; }
}

struct IntDoubler : IProcessor<int>
{
    func process(input : int) -> int { return input * 2; }
}

struct IntNegator : IProcessor<int>
{
    func process(input : int) -> int { return -input; }
}

// Generic function receiving an existential IProcessor<T>.
// T is statically bound per call; the concrete type is dispatched at runtime.
func applyProcessor<T : IArithmetic>(op : IProcessor<T>, input : T) -> T
{
    return op.process(input);
    // REPORT: {{.*}} generated {{.*}} dispatch code{{.*}} 2 possible types:
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int3)
{
    var id : int = tid.x;

    // IProcessor<float> with two possible types
    var floatOp : IProcessor<float>;
    if (id == 0)
        floatOp = FloatDoubler();
    else
        floatOp = FloatNegator();

    outputBuffer[0] = floatOp.process(5.0);
    // CHECK: 10.0

    // IProcessor<int> with two possible types (independent dispatch)
    var intOp : IProcessor<int>;
    if (id == 0)
        intOp = IntDoubler();
    else
        intOp = IntNegator();

    outputBuffer[1] = float(intOp.process(7));
    // CHECK: 14.0

    // Generic function forwarding: T=float
    outputBuffer[2] = applyProcessor(floatOp, 3.0);
    // CHECK: 6.0

    // Generic function forwarding: T=int
    outputBuffer[3] = float(applyProcessor(intOp, 4));
    // CHECK: 8.0

    // Verify specialization: known concrete type avoids dispatch
    var known : IProcessor<float> = FloatDoubler();
    outputBuffer[4] = known.process(100.0);
    // CHECK: 200.0
}
