// Test that an autodiff-marked static generic requirement returning an
// unconstrained associated type now conforms correctly.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct DiffParams : IDifferentiable
{
    var value : float;
}

interface IFoo
{
    associatedtype Params;

    [BackwardDifferentiable]
    static func decode<let N : uint>() -> Params;
}

struct Foo : IFoo
{
    typealias Params = DiffParams;

    [BackwardDifferentiable]
    static func decode<let N : uint>() -> Params
    {
        var params : Params;
        params.value = float(N) + 1.0f;
        return params;
    }
}

func makeFooParams() -> DiffParams
{
    return Foo.decode<4>();
}

[BackwardDifferentiable]
func apply<T : IFoo>(y : float) -> float
{
    let params = T.decode<4>();
    return y * y;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = makeFooParams().value; // CHECK: 5.0
    outputBuffer[1] = apply<Foo>(3.0f); // CHECK: 9.0

    var dy = diffPair(3.0f);
    bwd_diff(apply<Foo>)(dy, 1.0f);
    outputBuffer[2] = dy.d; // CHECK: 6.0
}
