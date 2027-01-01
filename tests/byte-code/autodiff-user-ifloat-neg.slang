//TEST:INTERPRET(filecheck=CHECK):

// Regression for shader-slang/slang#12871. Keep the `(int)` casts of the autodiff result: the bug
// was a signed-int cast in the byte-code interpreter (a negative float→int printed "0 0" on aarch64),
// so simplifying these to `%f` would silently drop the coverage. The autodiff itself is correct.

// Most of the `IFloat` surface below exists only to satisfy conformance; the tested expression
// exercises `mul` (via `x*x`), `neg` (via unary `-`), and `__init`.
struct MyFloat : IFloat, IDifferentiable
{
    var v : float;
    [Differentiable] init(value : float) { v = value; }
    [Differentiable] init(other : MyFloat) { v = other.v; }
    [Differentiable] func toFloat() -> float { return v; }
    [Differentiable] func add(o : MyFloat) -> MyFloat { return MyFloat(v + o.v); }
    [Differentiable] func sub(o : MyFloat) -> MyFloat { return MyFloat(v - o.v); }
    [Differentiable] func mul(o : MyFloat) -> MyFloat { return MyFloat(v * o.v); }
    [Differentiable] func div(o : MyFloat) -> MyFloat { return MyFloat(v / o.v); }
    [Differentiable] func mod(o : MyFloat) -> MyFloat { return MyFloat(v % o.v); }
    [Differentiable] func neg() -> MyFloat { return MyFloat(-v); }
    [Differentiable] func scale<T : __BuiltinFloatingPointType>(s : T) -> MyFloat { return MyFloat(v * s.toFloat()); }
    func equals(o : MyFloat) -> bool { return v == o.v; }
    func lessThan(o : MyFloat) -> bool { return v < o.v; }
    func lessThanOrEquals(o : MyFloat) -> bool { return v <= o.v; }
}

[Differentiable]
func squareNeg(x : MyFloat) -> MyFloat { return -(x * x); }

func main()
{
    let fwdSquareNeg = fwd_diff(squareNeg)(diffPair(MyFloat(3.0), MyFloat(1.0)));
    //CHECK: -9 -6
    printf("%d %d\n", int(fwdSquareNeg.p.v), int(fwdSquareNeg.d.v));
}
