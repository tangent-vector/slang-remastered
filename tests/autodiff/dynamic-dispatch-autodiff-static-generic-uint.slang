// Test calling a static differentiable generic requirement through dynamic dispatch,
// where the generic value parameter is `uint`.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[anyValueSize(16)]
interface IInterface
{
    [Differentiable]
    static func calc<let N : uint>(v : vector<float, N>) -> float;
}

struct A : IInterface
{
    [Differentiable]
    static func calc<let N : uint>(v : vector<float, N>) -> float
    {
        var sum : float = 0.0f;
        [ForceUnroll]
        for (var i : uint = 0; i < N; i++)
            sum += v[int(i)];
        return sum;
    }
}

struct B : IInterface
{
    [Differentiable]
    static func calc<let N : uint>(v : vector<float, N>) -> float
    {
        var sum : float = 0.0f;
        [ForceUnroll]
        for (var i : uint = 0; i < N; i++)
            sum += 2.0f * v[int(i)];
        return sum;
    }
}

[Differentiable]
func run(obj : IInterface, v : vector<float, 4>) -> float
{
    return obj.calc(v);
}

//TEST_INPUT: type_conformance A:IInterface = 0
//TEST_INPUT: type_conformance B:IInterface = 1

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var dp = diffPair(
        vector<float, 4>(1.0f, 2.0f, 3.0f, 4.0f),
        vector<float, 4>(0.0f, 0.0f, 0.0f, 0.0f));

    var obj = createDynamicObject<IInterface>(dispatchThreadID.x, 0);
    bwd_diff(run)(obj, dp, 1.0f);
    outputBuffer[0] = dp.d[0]; // CHECK: 1.0
    outputBuffer[1] = dp.d[1]; // CHECK: 1.0

    dp = diffPair(
        vector<float, 4>(1.0f, 2.0f, 3.0f, 4.0f),
        vector<float, 4>(0.0f, 0.0f, 0.0f, 0.0f));
    obj = createDynamicObject<IInterface>(dispatchThreadID.x + 1, 0);
    bwd_diff(run)(obj, dp, 1.0f);
    outputBuffer[2] = dp.d[0]; // CHECK: 2.0
    outputBuffer[3] = dp.d[1]; // CHECK: 2.0
}
