//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat3 = DifferentialPair<float3>;
typealias dfloat3 = float3.Differential;

typealias dpfloat2 = DifferentialPair<float2>;
typealias dfloat2 = float2.Differential;

interface IFoo : IDifferentiable
{
    [Differentiable] init(val : float);
    [Differentiable] func add(other : This) -> This;
}

struct FooImpl : IFoo
{
    var value : float;

    [Differentiable]
    init(val : float)
    {
        value = val;
    }

    [Differentiable]
    func add(other : This) -> This
    {
        var result : This;
        result.value = this.value + other.value;
        return result;
    }
}

[BackwardDifferentiable]
func simple<T : IFoo>(x : T, y : float) -> T
{
    return T(y).add(x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var fooImpl : FooImpl = FooImpl(2.0);
        var fooImplDiff : FooImpl.Differential = FooImpl(1.5);
        var dpImpl : DifferentialPair<FooImpl> = DifferentialPair<FooImpl>(fooImpl, FooImpl(0.0));
        var dpY : DifferentialPair<float> = DifferentialPair<float>(1.5f, 0.0f);

        bwd_diff(simple)(dpImpl, dpY, fooImplDiff);
        outputBuffer[0] = dpImpl.d.value; // CHECK: 1.5
        outputBuffer[1] = dpY.d; // CHECK-NEXT: 1.5
    }
}
