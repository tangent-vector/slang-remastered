// A struct can implement multiple specializations of the same generic
// interface. Each specialization participates independently in dynamic
// dispatch when used through the corresponding existential type.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IProcessor<T : IArithmetic>
{
    func process(input : T) -> T;
}

struct Universal : IProcessor<float>, IProcessor<int>
{
    func process(input : float) -> float { return input * 2.0; }
    func process(input : int) -> int { return input * 3; }
}

struct FloatOnly : IProcessor<float>
{
    func process(input : float) -> float { return -input; }
}

struct IntOnly : IProcessor<int>
{
    func process(input : int) -> int { return -input; }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int3)
{
    var id : int = tid.x;

    // Universal as IProcessor<float>, dispatched against FloatOnly
    var floatOp : IProcessor<float>;
    if (id == 0)
        floatOp = Universal();
    else
        floatOp = FloatOnly();

    // Universal.process(float) returns 5*2 = 10
    outputBuffer[0] = floatOp.process(5.0);
    // CHECK: 10.0
    // REPORT: {{.*}} generated {{.*}} dispatch code{{.*}} 2 possible types:

    // Universal as IProcessor<int>, dispatched against IntOnly
    var intOp : IProcessor<int>;
    if (id == 0)
        intOp = Universal();
    else
        intOp = IntOnly();

    // Universal.process(int) returns 5*3 = 15
    outputBuffer[1] = float(intOp.process(5));
    // CHECK: 15.0
    // REPORT: {{.*}} generated {{.*}} dispatch code{{.*}} 2 possible types:

    // Verify the two specializations are independent: using Universal
    // through IProcessor<float> does not affect IProcessor<int>
    var f : IProcessor<float> = Universal();
    var i : IProcessor<int> = Universal();
    outputBuffer[2] = f.process(7.0);
    // CHECK: 14.0
    outputBuffer[3] = float(i.process(7));
    // CHECK: 21.0
}
