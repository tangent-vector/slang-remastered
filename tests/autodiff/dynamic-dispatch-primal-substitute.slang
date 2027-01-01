//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

public interface IFoo
{
    [Differentiable]
    func bar(x : float, flag : bool) -> float;
}

public struct Foo : IFoo, IDifferentiable
{
    [Differentiable]
    public func _bar(x : float) -> float
    {
        return x;
    }

    public func bar(x : float, flag : bool) -> float
    {
        return _bar(x);
    }

    [Differentiable] [PrimalSubstituteOf(bar)]
    public func _dbar(x : float, flag : bool) -> float
    {
        return x * x * x * x * x;
    }
}

[Differentiable]
func test(foo : IFoo, x : float) -> float
{
    return foo.bar(x, true);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var f : Foo;
    // Direct call: must go through `bar` (no primal substitute), giving x.
    outputBuffer[0] = test(f, 2.0);
    // CHECK: 2.0

    // Forward diff: primal must come from the primal substitute `_dbar`, giving x^5.
    outputBuffer[1] = __fwd_diff(test)(f, diffPair(2.0, 1.0)).p;
    // CHECK: 32.0

    // Forward diff: differential must come from `_dbar`, giving d/dx(x^5) = 5 x^4.
    outputBuffer[2] = __fwd_diff(test)(f, diffPair(2.0, 1.0)).d;
    // CHECK: 80.0

    // Backward diff: differential must come from `_dbar`, giving d/dx(x^5) = 5 x^4.
    var grad : float = 1.0f;
    var pair = diffPair(2.0, 0.0);
    __bwd_diff(test)(f, pair, grad);
    outputBuffer[3] = pair.d;
    // CHECK: 80.0
}
