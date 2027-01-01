// Test that a type conforming to IDifferentiable works without dmul (removed in PR #9808).
// Only dzero and dadd are required; dmul is no longer part of the interface.

//TEST:INTERPRET(filecheck=CHECK):

struct MyFloat : IDifferentiable
{
    typealias Differential = MyFloat;
    var val : float;

    // Only dzero and dadd are needed, no dmul.
    [Differentiable]
    static func dzero() -> MyFloat { return MyFloat(0.0); }

    [Differentiable]
    static func dadd(a : MyFloat, b : MyFloat) -> MyFloat { return MyFloat(a.val + b.val); }
}

[ForwardDifferentiable]
func useMyFloat(a : MyFloat, t : float) -> float
{
    return a.val * t;
}

func main()
{
    var a : MyFloat = MyFloat(3.0);
    // d/dt(a.val * t) = a.val = 3.0
    let result = fwd_diff(useMyFloat)(
        DifferentialPair<MyFloat>(a, MyFloat.dzero()),
        DifferentialPair<float>(2.0, 1.0));
    // CHECK: 3.0
    printf("%f\n", result.d);
}
