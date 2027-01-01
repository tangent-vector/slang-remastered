//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IFoo : IDifferentiable
{
    [Differentiable]
    init<T : IFoo>(d : T);

    [Differentiable]
    static func create(d : Differential) -> This;

    [Differentiable]
    func getVal() -> float;
}

struct Impl : IFoo
{
    var x : float;
    [Differentiable]
    init<T : IFoo>(d : T)
    {
        this = Impl(d);
    }

    [Differentiable]
    static func create(d : Differential) -> This
    {
        var v : This;
        v.x = d.x * d.x;
        return v;
    }

    [Differentiable]
    func getVal() -> float { return x; }
}

[Differentiable]
func test<T:IFoo>(d : T.Differential) -> float
{
    return T.create(d).getVal();
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadId : uint)
{
    var d : Impl.Differential;
    d.x = 3.0;
    var dd : Impl.Differential;
    dd.x = 1.0;
    outputBuffer[0] = fwd_diff(test<Impl>)(diffPair(d, dd)).d;
    // CHECK: 6.0
}
