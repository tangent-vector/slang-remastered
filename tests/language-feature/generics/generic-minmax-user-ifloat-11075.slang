//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// A user type conforming to `IFloat` needs no new members for the generic `min`/`max` overloads
// (shader-slang/slang#11075): it inherits default `__min`/`__max` that order values with its own
// `lessThan`, as the `IComparable` overloads always did. `lessThan` here is deliberately reversed,
// so the results show which ordering was used.

struct ReversedOrder : IFloat
{
    var v : float;
    [Differentiable] init(value : float) { v = value; }
    [Differentiable] init(other : ReversedOrder) { v = other.v; }
    [Differentiable] func toFloat() -> float { return v; }
    [Differentiable] func add(o : ReversedOrder) -> ReversedOrder { return ReversedOrder(v + o.v); }
    [Differentiable] func sub(o : ReversedOrder) -> ReversedOrder { return ReversedOrder(v - o.v); }
    [Differentiable] func mul(o : ReversedOrder) -> ReversedOrder { return ReversedOrder(v * o.v); }
    [Differentiable] func div(o : ReversedOrder) -> ReversedOrder { return ReversedOrder(v / o.v); }
    [Differentiable] func mod(o : ReversedOrder) -> ReversedOrder { return ReversedOrder(v % o.v); }
    [Differentiable] func neg() -> ReversedOrder { return ReversedOrder(-v); }
    [Differentiable] func scale<T : __BuiltinFloatingPointType>(s : T) -> ReversedOrder { return ReversedOrder(v * s.toFloat()); }
    func equals(o : ReversedOrder) -> bool { return v == o.v; }
    func lessThan(o : ReversedOrder) -> bool { return v > o.v; }
    func lessThanOrEquals(o : ReversedOrder) -> bool { return v >= o.v; }
}

func genMin<T : IFloat>(a : T, b : T) -> T
{
    return min(a, b);
}
func genMax<T : IFloat>(a : T, b : T) -> T
{
    return max(a, b);
}

//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    outputBuffer[0] = genMin(ReversedOrder(1.0), ReversedOrder(2.0)).v; // CHECK: 2.0
    outputBuffer[1] = genMax(ReversedOrder(1.0), ReversedOrder(2.0)).v; // CHECK: 1.0
}
