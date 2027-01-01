//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IFoo : IDifferentiable
{
    func myFunc() -> float;
}

struct Bar: IDifferentiable
{
    var y : float;
}

struct Foo :  IFoo
{
    typealias Differential = Bar;

    [DerivativeMember(Differential.y)]
    var x : float;

    [BackwardDifferentiable]
    func myFunc() -> float
    {
        return x * x;
    }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=g_output
param g_output : RWStructuredBuffer<float>;

[BackwardDifferentiable]
func wrapper(f : Foo) -> float
{
    return f.myFunc();
}

[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] thread_id : uint3)
{
    var di = diffPair(Foo(1.0f), Bar(0.0f));
    bwd_diff(wrapper)(di, 1.0f);

    // CHECK: 2.0
    g_output[0] = di.d.y;
}
